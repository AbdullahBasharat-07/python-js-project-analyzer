// analysis_js.h - PHASES 3-5 for JavaScript
//  * dependency graph : which JavaScript file imports / requires which project file
//  * cross-language   : Python <-> JavaScript files that start or load each other
//  * dead code rules  : unused functions, classes, methods, imports, files, unreachable code
//  * extra rules      : risky or messy patterns (var, ==, eval, innerHTML, console.log, ...)
// Everything is stored in the same Project structure as the Python analysis.
#pragma once
#include "common.h"
#include "analysis.h"
#include "parser_js.h"

static const listof<text> kJsExts = {".js", ".mjs", ".cjs", ".jsx"};

func isJsPath(const text& p) -> truth {
    for (const text& e : kJsExts) when (endswith(lower(p), e)) give yes;
    give no;
}

// ---------------------------------------------------------------- resolving an import path
// "./lib/math" written in src/app.js  ->  index of src/lib/math.js (or src/lib/math/index.js), or -1
func resolveJsPath(const unordered_map<text, whole>& jsByPath, const text& norm) -> whole {
    auto it = jsByPath.find(norm);
    when (it != jsByPath.end()) give it->second;
    for (const text& e : kJsExts) {
        it = jsByPath.find(norm + e);
        when (it != jsByPath.end()) give it->second;
    }
    for (const text& e : kJsExts) {
        it = jsByPath.find(norm + "/index" + e);
        when (it != jsByPath.end()) give it->second;
    }
    give -1;
}

func resolveJsSpec(const Project& P, const unordered_map<text, whole>& jsByPath, whole from, const text& spec, text& nonJsPath) -> whole {
    nonJsPath.clear();
    when (spec.empty() or contains(spec, "://") or startswith(spec, "node:")) give -1;
    truth relative = startswith(spec, "./") or startswith(spec, "../") or spec == "." or spec == "..";
    truth esc = no;
    when (relative) {
        text base = dirOf(P.files[from].path);
        text norm = normalizePosixPath(base.empty() ? spec : base + "/" + spec, esc);
        when (esc) give -1;
        whole hit = resolveJsPath(jsByPath, norm);
        when (hit < 0) nonJsPath = norm;        // maybe a .json / .css / .html file
        give hit;
    }
    // a path from the project root ("src/utils/log") works when the project uses a base folder
    text norm = normalizePosixPath(startswith(spec, "/") ? spec.substr(1) : spec, esc);
    when (esc or !contains(spec, "/") or startswith(spec, "@")) give -1;
    whole hit = resolveJsPath(jsByPath, norm);
    when (hit < 0) hit = resolveJsPath(jsByPath, "src/" + norm);
    give hit;
}

func buildJsDependencies(Project& P) -> nothing {
    unordered_map<text, whole> jsByPath;
    for (size_t i = 0; i < P.files.size(); i++) when (P.files[i].lang == 'J') jsByPath[P.files[i].path] = (whole)i;
    for (size_t i = 0; i < P.files.size(); i++) {
        FileInfo& f = P.files[i];
        when (f.lang != 'J') skip;
        for (size_t si = 0; si < f.imports.size(); si++) {
            text nonJs;
            whole j = resolveJsSpec(P, jsByPath, (whole)i, f.imports[si].spec, nonJs);
            when (j >= 0 and j != (whole)i) {
                P.dependsOn[i].insert(j);
                P.usedBy[j].insert((whole)i);
                P.importTargets[i][si].push_back(j);
            }
            // import data from './config.json' / './style.css': a non-JavaScript file the project uses
            elif (j < 0 and !nonJs.empty()) f.resourceRefs.push_back(ResourceRef{nonJs, yes});
        }
    }
}

// ---------------------------------------------------------------- file classification
func classifyJsFiles(Project& P) -> nothing {
    static const unordered_set<text> entryNames = {"index.js", "main.js", "app.js", "server.js", "cli.js", "start.js",
        "run.js", "bin.js", "gulpfile.js", "index.mjs", "main.mjs", "index.cjs", "main.cjs", "index.jsx", "main.jsx"};
    for (FileInfo& f : P.files) {
        when (f.lang != 'J') skip;
        text base = lower(baseName(f.path));
        truth inTestDir = no;
        for (const text& part : split(dirOf(f.path), "/")) when (part == "test" or part == "tests" or part == "__tests__" or part == "spec" or part == "__mocks__") inTestDir = yes;
        f.isTest = inTestDir or contains(base, ".test.") or contains(base, ".spec.");
        truth isConfig = contains(base, ".config.") or startswith(base, ".") or endswith(base, "rc.js");
        f.isEntry = f.hasRequireMain or isConfig or entryNames.count(base) > 0 or has(P.entryHints, f.path);
    }
}

// ---------------------------------------------------------------- is an exported name used by another file?
// Follows re-exports (export { x } from './a') through the project.
func isJsExportUsed(const Project& P, whole defFile, const text& exportName) -> truth {
    listof<pair<whole, text>> queue = {{defFile, exportName}};
    set<pair<whole, text>> seen = {{defFile, exportName}};
    for (size_t q = 0; q < queue.size(); q++) {
        whole cur = queue[q].first;
        text nm = queue[q].second;
        for (whole g : P.usedBy[cur]) {
            const FileInfo& gf = P.files[g];
            when (gf.lang != 'J') skip;
            for (size_t si = 0; si < gf.imports.size(); si++) {
                when (!has(P.importTargets[g][si], cur)) skip;
                const ImportStmt& s = gf.imports[si];
                for (size_t k = 0; k < s.names.size(); k++) {
                    truth matches = (s.names[k] == nm) or s.names[k] == "*";
                    when (!matches) skip;
                    when (s.isReexport) {
                        // the other file hands the name on: follow it
                        text again = s.names[k] == "*" ? nm : s.names[k];
                        for (const JsExport& e : gf.exports) when (e.reexport and (e.name == again or e.name == "*")) {
                            when (!seen.count({g, e.name == "*" ? again : e.name})) { seen.insert({g, e.name == "*" ? again : e.name}); queue.push_back({g, e.name == "*" ? again : e.name}); }
                        }
                        when (s.names[k] == "*" and s.bound.empty()) give yes;     // export * : cannot see further, assume used
                        skip;
                    }
                    when (k >= s.bound.size()) give yes;                           // require('x') with no name, dynamic import(): cannot see use
                    auto it = gf.useCount.find(s.bound[k]);
                    when (it != gf.useCount.end() and it->second > 0) give yes;
                    // imported, then handed on again:  module.exports = { name }   /   export { name }
                    for (const JsExport& e : gf.exports) when (!e.reexport and e.local == s.bound[k]) {
                        when (gf.isEntry or P.usedBy[g].empty()) give yes;          // outside code may use it
                        when (!seen.count({g, e.name})) { seen.insert({g, e.name}); queue.push_back({g, e.name}); }
                    }
                }
            }
        }
    }
    give no;
}

// ---------------------------------------------------------------- dead code
func findJsDeadCode(Project& P) -> nothing {
    size_t n = P.files.size();
    for (size_t i = 0; i < n; i++) {
        const FileInfo& f = P.files[i];
        when (f.lang != 'J') skip;
        const listof<Token>& tk = f.jtoks;
        truth libraryFile = f.isEntry or P.usedBy[i].empty();        // outside code may import its exports

        // which local names does this file export, and under which export names?
        auto exportNames = [&](const text& local) -> listof<text> {
            listof<text> r;
            for (const JsExport& e : f.exports) when (!e.reexport and e.local == local and !local.empty()) r.push_back(e.name);
            give r;
        };

        // --- unused functions and methods
        for (const FuncInfo& fn : f.funcs) {
            when (fn.scope == 'N' or f.isTest) skip;
            when (fn.name == "constructor" or fn.name == "main" or startswith(fn.name, "test") or
                  startswith(fn.name, "before") or startswith(fn.name, "after")) skip;
            when ((startswith(fn.name, "on") or startswith(fn.name, "handle")) and fn.scope == 'M') skip;
            truth frameworkClass = no;
            when (fn.scope == 'M')
                for (const ClassInfo& c : f.classes)
                    when (c.name == fn.className) for (const text& d : c.decorators) when (startswith(d, "extends:")) frameworkClass = yes;
            when (frameworkClass or (fn.scope == 'M' and fn.name == "render")) skip;
            whole total = 0;
            auto it = f.useCount.find(fn.name);
            when (it != f.useCount.end()) total = it->second;
            whole inner = jsUses(tk, fn.startIdx, fn.endIdx, fn.name);
            truth used = (total - inner) > 0;
            when (!used and fn.scope == 'T') {
                listof<text> outs = exportNames(fn.name);
                for (const text& en : outs) {
                    when (libraryFile or isJsExportUsed(P, (whole)i, en)) used = yes;
                }
            }
            when (!used and fn.scope == 'M') {
                whole elsewhere = 0;
                for (size_t g = 0; g < n; g++) when ((whole)g != (whole)i and P.files[g].lang == 'J') {
                    auto gi = P.files[g].useCount.find(fn.name);
                    when (gi != P.files[g].useCount.end()) elsewhere += gi->second;
                }
                used = elsewhere > 0;
            }
            when (!used) {
                DeadItem d;
                d.file = f.path; d.line = fn.line; d.endLine = fn.endLine; d.lang = "JavaScript";
                d.kind = fn.scope == 'M' ? "method" : "function";
                d.name = fn.scope == 'M' ? fn.className + "." + fn.name : fn.name;
                d.reason = "Never called anywhere in the project";
                P.dead.push_back(d);
            }
        }

        // --- unused classes
        for (const ClassInfo& c : f.classes) {
            when (c.scope != 'T' or f.isTest) skip;
            whole total = 0;
            auto it = f.useCount.find(c.name);
            when (it != f.useCount.end()) total = it->second;
            whole inner = jsUses(tk, c.startIdx, c.endIdx, c.name);
            truth used = (total - inner) > 0;
            when (!used) {
                for (const text& en : exportNames(c.name)) when (libraryFile or isJsExportUsed(P, (whole)i, en)) used = yes;
            }
            when (!used) {
                DeadItem d;
                d.file = f.path; d.line = c.line; d.endLine = c.endLine; d.lang = "JavaScript";
                d.kind = "class"; d.name = c.name;
                d.reason = "Class is never used anywhere in the project";
                P.dead.push_back(d);
            }
        }

        // --- unused imports
        for (const ImportStmt& s : f.imports) {
            when (s.isReexport or s.isDynamic) skip;
            for (size_t k = 0; k < s.bound.size(); k++) {
                const text& b = s.bound[k];
                when (b == "React") skip;                                   // JSX uses it without naming it
                auto it = f.useCount.find(b);
                truth handedOn = no;                                        // module.exports = { b }  /  export { b }
                for (const JsExport& e : f.exports) when (!e.reexport and e.local == b) handedOn = yes;
                when (!handedOn and (it == f.useCount.end() or it->second == 0)) {
                    DeadItem d;
                    d.file = f.path; d.line = s.line; d.endLine = s.line; d.lang = "JavaScript";
                    d.kind = "import"; d.name = b;
                    d.reason = "Imported but never used in this file";
                    P.dead.push_back(d);
                }
            }
        }

        // --- unreachable code
        for (const Unreach& u : f.unreachable) {
            DeadItem d;
            d.file = f.path; d.line = u.line; d.endLine = u.endLine; d.lang = "JavaScript";
            d.kind = "unreachable";
            d.name = to_string(u.count) + (u.count == 1 ? " statement" : " statements");
            d.reason = "Comes after return / throw / break / continue, so it can never run";
            P.dead.push_back(d);
        }

        // --- file nobody imports
        when (P.usedBy[i].empty() and !f.isEntry and !f.isTest and f.codeLines > 0) {
            DeadItem d;
            d.file = f.path; d.line = 1; d.endLine = f.lex.totalLines; d.lang = "JavaScript";
            d.kind = "file"; d.name = f.path;
            d.reason = "No other project file imports this file, and it is not a program entry point";
            P.dead.push_back(d);
        }
    }
}

// ---------------------------------------------------------------- rules that look for risky or messy patterns
func makeJsFindings(Project& P) -> nothing {
    for (const FileInfo& f : P.files) {
        when (f.lang != 'J') skip;
        auto lines = [&](const text& rule) -> listof<whole> {
            auto it = f.jsHits.find(rule);
            give it == f.jsHits.end() ? listof<whole>() : it->second;
        };
        for (whole ln : lines("eval-use"))
            addFinding(P, f.path, ln, "weakness", "HIGH", "eval-use",
                "eval() or new Function() runs text as code",
                "Replace it with a normal function, JSON.parse, or a lookup table.");
        for (whole ln : lines("inner-html"))
            addFinding(P, f.path, ln, "weakness", "MEDIUM", "inner-html",
                "Writing to innerHTML can allow script injection (XSS)",
                "Use textContent, or sanitize the HTML before inserting it.");
        for (whole ln : lines("document-write"))
            addFinding(P, f.path, ln, "weakness", "LOW", "document-write",
                "document.write() blocks page loading and is unsafe",
                "Create elements with document.createElement and append them.");
        for (whole ln : lines("debugger"))
            addFinding(P, f.path, ln, "weakness", "LOW", "debugger",
                "A debugger statement is left in the code",
                "Remove it before sharing or releasing the code.");
        listof<whole> vars = lines("no-var");
        when (!vars.empty())
            addFinding(P, f.path, vars[0], "weakness", "LOW", "no-var",
                "'var' is used " + to_string(vars.size()) + " time(s); it has confusing scope rules",
                "Use 'const' (or 'let' when the value changes).", (whole)vars.size());
        listof<whole> eq = lines("loose-equality");
        when (!eq.empty())
            addFinding(P, f.path, eq[0], "weakness", "LOW", "loose-equality",
                "'==' / '!=' is used " + to_string(eq.size()) + " time(s) and converts types silently",
                "Use '===' and '!==' so values are compared without type conversion.", (whole)eq.size());
        listof<whole> logs = lines("console-log");
        when (logs.size() >= 3)
            addFinding(P, f.path, logs[0], "weakness", "LOW", "console-log",
                to_string(logs.size()) + " console.log/debug calls are left in the code",
                "Remove debug output or use a real logging library.", (whole)logs.size());
    }
}
