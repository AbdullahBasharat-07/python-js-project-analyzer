// analysis.h - PHASES 3-5: SYMBOL TABLE, DEPENDENCY GRAPH, ANALYSIS RULES
//  * module table      : which file is which Python module
//  * dependency graph  : which project file imports which project file
//  * cycles            : files that depend on each other in a loop
//  * dead code rules   : unused functions, classes, methods, imports, files, unreachable code
//  * strengths / weaknesses rules (with an improvement suggestion for each weakness)
#pragma once
#include "common.h"
#include "parser.h"

struct DeadItem {
    text file;
    whole line = 0;
    text kind;        // function | method | class | import | unreachable | file
    text name;
    text reason;
    whole endLine = 0;   // last line of the item (used to estimate how many lines a clean-up removes)
    text lang;           // Python | JavaScript
};

struct Finding {
    text file;
    whole line = 0;
    text kind;        // weakness | strength | risk
    text severity;    // HIGH | MEDIUM | LOW (weaknesses only)
    text rule;
    text message;
    text suggestion;
    // filled by scoring.h
    whole amount = 1;    // how many items the finding groups (dead-code finding)
    whole points = 0;    // score points lost (weakness) or gained (strength)
    text category;       // cleanliness | maintainability | complexity | safety | structure
    text why;            // plain explanation of why this matters
    text evidence;       // the code line that triggered the rule
    text lang;           // Python | JavaScript | (project)
};

struct ResourceFile {
    text path;
    set<whole> usedBy; // Python files that open, load, execute, or link this non-Python file
};

struct Project {
    text root, name;
    listof<FileInfo> files;
    listof<text> projectOtherPaths;         // all non-Python files on disk (for resolving references)
    listof<ResourceFile> resources;         // non-Python files actually used by >= 1 Python file
    listof<set<whole>> usesResource;        // per Python file: indices into resources
    listof<text> globalSysPaths;            // sys.path roots discovered across project files
    unordered_map<text, whole> moduleExact;
    unordered_map<text, listof<whole>> suffixIndex;
    listof<set<whole>> dependsOn, usedBy;
    listof<listof<listof<whole>>> importTargets; // per file, per ImportStmt: resolved target file indices
    listof<listof<whole>> cycles;
    listof<whole> cycleId;
    listof<text> rating;
    listof<whole> score;                    // per file, 0-100 (scoring.h)
    listof<listof<whole>> catScore;         // per file, per category (scoring.h)
    listof<DeadItem> dead;
    listof<Finding> findings;
    listof<text> entryHints;                // files named as entry points in package.json
    whole skippedFiles = 0;
};

// ---------------------------------------------------------------- symbol table
func buildModuleNames(Project& P) -> nothing {
    for (size_t i = 0; i < P.files.size(); i++) {
        FileInfo& f = P.files[i];
        when (f.lang != 'P') skip;
        text noExt = f.path.substr(0, f.path.size() - 3);          // remove ".py"
        listof<text> parts = split(noExt, "/");
        f.isInit = (parts.back() == "__init__");
        when (f.isInit) parts.pop_back();
        f.module = joinPart(parts, 0, parts.size());
        f.package = f.isInit ? f.module : joinPart(parts, 0, parts.size() > 0 ? parts.size() - 1 : 0);
        when (!f.module.empty()) {
            when (!P.moduleExact.count(f.module)) P.moduleExact[f.module] = (whole)i;
            for (size_t k = 0; k < parts.size(); k++)
                P.suffixIndex[joinPart(parts, k, parts.size())].push_back((whole)i);
        }
    }
    // collect unique sys.path roots across the project (e.g. src/ added by entry/test scripts)
    for (const FileInfo& f : P.files)
        for (const text& sp : f.sysPaths)
            when (!has(P.globalSysPaths, sp)) P.globalSysPaths.push_back(sp);
}

func resolveSuffix(const Project& P, const text& dotted, whole from) -> whole {
    auto it = P.suffixIndex.find(dotted);
    when (it == P.suffixIndex.end()) give -1;
    const listof<whole>& c = it->second;
    when (c.size() == 1) give c[0];
    for (whole j : c) when (P.files[j].module == dotted) give j;
    text dir = dirOf(P.files[from].path);
    for (whole j : c) when (dirOf(P.files[j].path) == dir) give j;
    // prefer the candidate in the closest enclosing subtree, then shortest module path
    whole best = c[0], bestDepth = commonDirPrefixDepth(dir, dirOf(P.files[c[0]].path));
    for (whole j : c) {
        whole d = commonDirPrefixDepth(dir, dirOf(P.files[j].path));
        when (d > bestDepth or (d == bestDepth and P.files[j].module.size() < P.files[best].module.size())) {
            best = j;
            bestDepth = d;
        }
    }
    give best;
}

func exactModule(const Project& P, const text& m) -> whole {
    auto it = P.moduleExact.find(m);
    give it == P.moduleExact.end() ? -1 : it->second;
}

// resolves a dotted module name using: (1) file's sys.path additions, (2) project root,
// (3) file's own folder, (4) project-wide sys.path roots, (5) suffix index fallback.
func resolveModuleForFile(const Project& P, const text& dotted, whole from) -> whole {
    when (dotted.empty()) give -1;
    for (const text& sp : P.files[from].sysPaths) {
        text cand = sp.empty() ? dotted : replace_all(sp, "/", ".") + "." + dotted;
        whole j = exactModule(P, cand);
        when (j >= 0) give j;
    }
    whole rootHit = exactModule(P, dotted);
    when (rootHit >= 0) give rootHit;
    text fDir = dirOf(P.files[from].path);
    when (!fDir.empty()) {
        whole localHit = exactModule(P, replace_all(fDir, "/", ".") + "." + dotted);
        when (localHit >= 0) give localHit;
    }
    for (const text& sp : P.globalSysPaths) {
        text cand = sp.empty() ? dotted : replace_all(sp, "/", ".") + "." + dotted;
        whole j = exactModule(P, cand);
        when (j >= 0) give j;
    }
    give resolveSuffix(P, dotted, from);
}

// ---------------------------------------------------------------- dependency graph
func buildDependencies(Project& P) -> nothing {
    size_t n = P.files.size();
    P.dependsOn.assign(n, set<whole>());
    P.usedBy.assign(n, set<whole>());
    P.importTargets.assign(n, listof<listof<whole>>());
    for (size_t i = 0; i < n; i++) {
        const FileInfo& f = P.files[i];
        P.importTargets[i].resize(f.imports.size());
        when (f.lang != 'P') skip;                   // JavaScript imports are resolved in analysis_js.h
        for (size_t si = 0; si < f.imports.size(); si++) {
            const ImportStmt& s = f.imports[si];
            set<whole> targets;
            when (!s.isFrom) {
                text m = s.module;
                during (yes) {
                    whole j = resolveModuleForFile(P, m, (whole)i);
                    when (j >= 0) { targets.insert(j); stop; }
                    size_t pos = m.rfind('.');
                    when (pos == text::npos) stop;
                    m = m.substr(0, pos);
                }
            }
            elif (s.level == 0) {
                truth anyNonSubmodule = s.names.empty();
                for (const text& nm : s.names) {
                    when (nm == "*") { anyNonSubmodule = yes; skip; }
                    whole j2 = resolveModuleForFile(P, s.module + "." + nm, (whole)i);
                    when (j2 >= 0) targets.insert(j2);
                    otherwise anyNonSubmodule = yes;
                }
                whole j = resolveModuleForFile(P, s.module, (whole)i);
                when (j >= 0 and (!P.files[j].isInit or anyNonSubmodule)) targets.insert(j);
            }
            otherwise {
                listof<text> parts = f.package.empty() ? listof<text>() : split(f.package, ".");
                size_t up = (size_t)s.level - 1;
                when (up <= parts.size()) {
                    text base = joinPart(parts, 0, parts.size() - up);
                    text target = s.module.empty() ? base : (base.empty() ? s.module : base + "." + s.module);
                    truth anyNonSubmodule = s.names.empty();
                    for (const text& nm : s.names) {
                        when (nm == "*") { anyNonSubmodule = yes; skip; }
                        whole j2 = exactModule(P, target.empty() ? nm : target + "." + nm);
                        when (j2 >= 0) targets.insert(j2);
                        otherwise anyNonSubmodule = yes;
                    }
                    // "from . import submod" imports the submodule file, not __init__.py,
                    // unless a non-submodule name (or *) is also imported from the package
                    whole j = target.empty() ? -1 : exactModule(P, target);
                    when (j >= 0 and (!s.module.empty() or anyNonSubmodule)) targets.insert(j);
                }
            }
            for (whole j : targets)
                when (j != (whole)i) {
                    P.dependsOn[i].insert(j);
                    P.usedBy[j].insert((whole)i);
                    P.importTargets[i][si].push_back(j);
                }
        }
    }
}

// matches candidate non-Python file references against existing project files
func resolveResources(Project& P) -> nothing {
    size_t n = P.files.size();
    P.usesResource.assign(n, set<whole>());
    P.resources.clear();
    // files that are analysed themselves (Python or JavaScript): a path to one of them is a dependency
    unordered_map<text, whole> fileByPath;
    for (size_t k = 0; k < n; k++) fileByPath[P.files[k].path] = (whole)k;
    auto tryFile = [&](const text& raw) -> whole {
        truth esc = no;
        text norm = normalizePosixPath(raw, esc);
        when (esc or norm.empty()) give -1;
        auto it = fileByPath.find(norm);
        give it == fileByPath.end() ? -1 : it->second;
    };

    unordered_map<text, whole> otherIdxByPath;
    unordered_map<text, listof<whole>> otherByBase;
    for (size_t k = 0; k < P.projectOtherPaths.size(); k++) {
        const text& p = P.projectOtherPaths[k];
        otherIdxByPath[p] = (whole)k;
        otherByBase[baseName(p)].push_back((whole)k);
    }

    auto tryPath = [&](const text& raw) -> whole {
        truth esc = no;
        text norm = normalizePosixPath(raw, esc);
        when (esc or norm.empty()) give -1;
        auto it = otherIdxByPath.find(norm);
        give it == otherIdxByPath.end() ? -1 : it->second;
    };

    unordered_map<text, whole> resIndexByPath;
    for (size_t i = 0; i < n; i++) {
        const text fileDir = dirOf(P.files[i].path);
        for (const ResourceRef& rr : P.files[i].resourceRefs) {
            // another Python / JavaScript file started or loaded by path (cross-language dependency)
            whole fileHit = rr.isAbsHint ? tryFile(rr.ref) : tryFile(fileDir.empty() ? rr.ref : fileDir + "/" + rr.ref);
            when (fileHit < 0 and !rr.isAbsHint) fileHit = tryFile(rr.ref);
            when (fileHit >= 0 and fileHit != (whole)i) {
                P.dependsOn[i].insert(fileHit);
                P.usedBy[fileHit].insert((whole)i);
                skip;
            }
            whole hit = -1;
            when (rr.isAbsHint) {
                hit = tryPath(rr.ref);
            } otherwise {
                hit = tryPath(fileDir.empty() ? rr.ref : fileDir + "/" + rr.ref);
                when (hit < 0) hit = tryPath(rr.ref);
                when (hit < 0 and !contains(rr.ref, "/") and !contains(rr.ref, "\\")) {
                    auto it = otherByBase.find(rr.ref);
                    when (it != otherByBase.end() and it->second.size() == 1) hit = it->second[0];
                }
            }
            when (hit >= 0) {
                const text& resPath = P.projectOtherPaths[hit];
                whole rIdx = -1;
                auto rit = resIndexByPath.find(resPath);
                when (rit == resIndexByPath.end()) {
                    rIdx = (whole)P.resources.size();
                    resIndexByPath[resPath] = rIdx;
                    P.resources.push_back(ResourceFile{resPath, {}});
                } otherwise rIdx = rit->second;
                P.resources[rIdx].usedBy.insert((whole)i);
                P.usesResource[i].insert(rIdx);
            }
        }
    }
}

// Tarjan's algorithm: groups of files that import each other in a loop
func findCycles(Project& P) -> nothing {
    size_t n = P.files.size();
    listof<whole> idx(n, -1), low(n, 0), stk;
    listof<truth> onStack(n, no);
    whole counter = 0;
    std::function<void(whole)> dfs = [&](whole v) {
        idx[v] = low[v] = counter++;
        stk.push_back(v);
        onStack[v] = yes;
        for (whole w : P.dependsOn[v]) {
            when (idx[w] == -1) { dfs(w); low[v] = min(low[v], low[w]); }
            elif (onStack[w]) low[v] = min(low[v], idx[w]);
        }
        when (low[v] == idx[v]) {
            listof<whole> comp;
            during (yes) {
                whole w = stk.back();
                stk.pop_back();
                onStack[w] = no;
                comp.push_back(w);
                when (w == v) stop;
            }
            when (comp.size() > 1) {
                sort(comp.begin(), comp.end());
                P.cycles.push_back(comp);
            }
        }
    };
    for (size_t v = 0; v < n; v++) when (idx[v] == -1) dfs((whole)v);
    P.cycleId.assign(n, -1);
    for (size_t c = 0; c < P.cycles.size(); c++)
        for (whole v : P.cycles[c]) P.cycleId[v] = (whole)c;
}

func classifyFiles(Project& P) -> nothing {
    static const unordered_set<text> entryNames = {"main.py", "app.py", "manage.py", "wsgi.py", "asgi.py",
        "setup.py", "cli.py", "run.py", "__main__.py", "server.py", "conftest.py"};
    for (FileInfo& f : P.files) {
        when (f.lang != 'P') skip;
        text base = baseName(f.path);
        listof<text> parts = split(dirOf(f.path), "/");
        truth inTestDir = no;
        for (const text& p : parts) when (p == "test" or p == "tests" or p == "testing") inTestDir = yes;
        f.isTest = inTestDir or startswith(base, "test_") or endswith(base, "_test.py") or base == "conftest.py";
        f.isEntry = f.hasMain or entryNames.count(base) > 0;
    }
}

// ---------------------------------------------------------------- dead code rules
func isBenignDecorator(const text& d) -> truth {
    text last = d.substr(d.rfind('.') == text::npos ? 0 : d.rfind('.') + 1);
    give last == "staticmethod" or last == "classmethod" or last == "property" or
         last == "abstractmethod" or last == "cached_property";
}

func hasFrameworkDecorator(const listof<text>& decos) -> truth {
    for (const text& d : decos) when (!isBenignDecorator(d)) give yes;
    give no;
}

// checks whether a top-level function or class is used in another file anywhere in the project,
// including aliased imports (from x import fn as alias) and re-export chains across folders.
func isSymbolUsedAcrossProject(const Project& P, whole defFile, const text& symName) -> truth {
    listof<pair<whole, text>> queue = {{defFile, symName}};
    set<pair<whole, text>> seen = {{defFile, symName}};
    for (size_t q = 0; q < queue.size(); q++) {
        whole curFile = queue[q].first;
        const text& curName = queue[q].second;
        for (whole g : P.usedBy[curFile]) {
            const FileInfo& gf = P.files[g];
            auto it2 = gf.useCount.find(curName);
            when (it2 != gf.useCount.end() and it2->second > 0) give yes;
            for (size_t si = 0; si < gf.imports.size(); si++) {
                when (!has(P.importTargets[g][si], curFile)) skip;
                const ImportStmt& s = gf.imports[si];
                when (!s.isFrom) skip;
                when ((gf.isInit or gf.hasAll) and
                      (has(s.names, curName) or has(s.names, text("*")))) give yes;
                for (size_t k = 0; k < s.names.size(); k++) {
                    when (s.names[k] == curName) {
                        const text& b = s.bound[k];
                        auto bit = gf.useCount.find(b);
                        when (bit != gf.useCount.end() and bit->second > 0) give yes;
                        when (!seen.count({g, b})) { seen.insert({g, b}); queue.push_back({g, b}); }
                    } elif (s.names[k] == "*") {
                        when (!seen.count({g, curName})) { seen.insert({g, curName}); queue.push_back({g, curName}); }
                    }
                }
            }
        }
    }
    give no;
}

func findDeadCode(Project& P) -> nothing {
    size_t n = P.files.size();
    unordered_map<text, whole> globalUse;
    for (const FileInfo& f : P.files)
        for (const auto& kv : f.useCount) globalUse[kv.first] += kv.second;

    for (size_t i = 0; i < n; i++) {
        const FileInfo& f = P.files[i];
        when (f.lang != 'P') skip;
        const listof<LogicalLine>& lines = f.lex.lines;

        // --- unused functions and methods
        for (const FuncInfo& fn : f.funcs) {
            when (fn.scope == 'N' or f.isTest) skip;
            when (startswith(fn.name, "__") or fn.name == "main" or startswith(fn.name, "test") or
                  startswith(fn.name, "setUp") or startswith(fn.name, "tearDown")) skip;
            when (hasFrameworkDecorator(fn.decorators)) skip;
            when (fn.scope == 'T' and f.hasAll) skip;
            whole total = 0;
            auto it = f.useCount.find(fn.name);
            when (it != f.useCount.end()) total = it->second;
            whole inner = (fn.endIdx > fn.startIdx) ? internalUses(lines, fn.startIdx + 1, fn.endIdx, fn.name) : 0;
            truth used = (total - inner) > 0;
            when (!used) {
                when (fn.scope == 'T') used = isSymbolUsedAcrossProject(P, (whole)i, fn.name);
                otherwise when (globalUse[fn.name] - total > 0) used = yes;
            }
            when (!used) {
                DeadItem d;
                d.file = f.path; d.line = fn.line;
                d.kind = fn.scope == 'M' ? "method" : "function";
                d.name = fn.scope == 'M' ? fn.className + "." + fn.name : fn.name;
                d.reason = "Never called anywhere in the project";
                d.endLine = fn.endLine; d.lang = "Python";
                P.dead.push_back(d);
            }
        }

        // --- unused classes
        for (const ClassInfo& c : f.classes) {
            when (c.scope != 'T' or f.isTest or startswith(c.name, "Test") or hasFrameworkDecorator(c.decorators)) skip;
            when (f.hasAll) skip;
            whole total = 0;
            auto it = f.useCount.find(c.name);
            when (it != f.useCount.end()) total = it->second;
            whole inner = (c.endIdx > c.startIdx) ? internalUses(lines, c.startIdx + 1, c.endIdx, c.name) : 0;
            truth used = (total - inner) > 0;
            when (!used) used = isSymbolUsedAcrossProject(P, (whole)i, c.name);
            when (!used) {
                DeadItem d;
                d.file = f.path; d.line = c.line; d.kind = "class"; d.name = c.name;
                d.reason = "Class is never used anywhere in the project";
                d.endLine = c.endLine; d.lang = "Python";
                P.dead.push_back(d);
            }
        }

        // --- unused imports
        when (!f.isInit and !f.hasAll) {
            for (const ImportStmt& s : f.imports) {
                when (s.module == "__future__") skip;
                for (size_t k = 0; k < s.bound.size(); k++) {
                    const text& b = s.bound[k];
                    when (b == "*") skip;
                    auto it = f.useCount.find(b);
                    when (it == f.useCount.end() or it->second == 0) {
                        DeadItem d;
                        d.file = f.path; d.line = s.line; d.kind = "import";
                        d.name = s.isFrom ? s.names[k] : s.module;
                        d.reason = "Imported but never used in this file";
                        d.endLine = s.line; d.lang = "Python";
                        P.dead.push_back(d);
                    }
                }
            }
        }

        // --- unreachable code
        for (const Unreach& u : f.unreachable) {
            DeadItem d;
            d.file = f.path; d.line = u.line; d.kind = "unreachable";
            d.name = to_string(u.count) + (u.count == 1 ? " statement" : " statements");
            d.reason = "Comes after return / raise / break / continue, so it can never run";
            d.endLine = u.endLine; d.lang = "Python";
            P.dead.push_back(d);
        }

        // --- file nobody imports
        when (P.usedBy[i].empty() and !f.isEntry and !f.isTest and !f.isInit and f.codeLines > 0) {
            DeadItem d;
            d.file = f.path; d.line = 1; d.kind = "file"; d.name = f.path;
            d.reason = "No other project file imports this file, and it is not a program entry point";
            d.endLine = f.lex.totalLines; d.lang = "Python";
            P.dead.push_back(d);
        }
    }
}

// ---------------------------------------------------------------- strengths and weaknesses
func addFinding(Project& P, const text& file, whole line, const text& kind, const text& sev,
                const text& rule, const text& msg, const text& sugg, whole amount = 1) -> nothing {
    Finding f;
    f.file = file; f.line = line; f.kind = kind; f.severity = sev; f.rule = rule;
    f.message = msg; f.suggestion = sugg; f.amount = amount;
    P.findings.push_back(f);
}

func makeFindings(Project& P) -> nothing {
    size_t n = P.files.size();
    unordered_map<text, whole> deadPerFile;
    for (const DeadItem& d : P.dead) deadPerFile[d.file]++;

    for (size_t i = 0; i < n; i++) {
        const FileInfo& f = P.files[i];
        const text& path = f.path;
        truth isJs = f.lang == 'J';
        whole fanOut = (whole)P.dependsOn[i].size(), fanIn = (whole)P.usedBy[i].size();

        whole funcCount = 0, maxLen = 0, maxDepth = 0, maxCx = 0, lenSum = 0, defs = 0, documented = 0;
        for (const FuncInfo& fn : f.funcs) {
            funcCount++;
            lenSum += fn.bodyLines;
            maxLen = max(maxLen, fn.bodyLines);
            maxDepth = max(maxDepth, fn.depth);
            maxCx = max(maxCx, fn.complexity);
            when (fn.scope != 'N' and !startswith(fn.name, "__")) { defs++; when (fn.hasDoc) documented++; }

            when (fn.bodyLines > 50)
                addFinding(P, path, fn.line, "weakness", fn.bodyLines > 100 ? "HIGH" : "MEDIUM", "long-function",
                    "Function " + fn.name + "() is " + to_string(fn.bodyLines) + " lines long",
                    "Split it into smaller functions that each do one job.");
            when (fn.depth >= 4)
                addFinding(P, path, fn.line, "weakness", fn.depth >= 6 ? "HIGH" : "MEDIUM", "deep-nesting",
                    "Function " + fn.name + "() has nesting depth " + to_string(fn.depth),
                    "Use early returns or move inner blocks into helper functions.");
            when (fn.complexity > 10)
                addFinding(P, path, fn.line, "weakness", fn.complexity > 20 ? "HIGH" : "MEDIUM", "high-complexity",
                    "Function " + fn.name + "() has complexity " + to_string(fn.complexity) + " (many branches)",
                    "Break the logic into smaller functions and simplify the conditions.");
            when (fn.params > 5)
                addFinding(P, path, fn.line, "weakness", "LOW", "many-parameters",
                    "Function " + fn.name + "() takes " + to_string(fn.params) + " parameters",
                    "Group related parameters into one object or dictionary.");
        }
        for (const ClassInfo& c : f.classes) when (c.scope != 'N') { defs++; when (c.hasDoc) documented++; }

        when (f.lex.totalLines > 500)
            addFinding(P, path, 1, "weakness", f.lex.totalLines > 1000 ? "MEDIUM" : "LOW", "large-file",
                "File has " + to_string(f.lex.totalLines) + " lines",
                "Split it into smaller modules, one per responsibility.");
        when (fanOut >= 8)
            addFinding(P, path, 1, "weakness", fanOut >= 15 ? "MEDIUM" : "LOW", "high-fan-out",
                "File depends on " + to_string(fanOut) + " other project files (tightly coupled)",
                "Reduce coupling: move shared code into a common module.");
        when (fanIn >= 8)
            addFinding(P, path, 1, "risk", "", "hub-file",
                to_string(fanIn) + " files depend on this file, so changes here affect many files",
                "Keep this file stable and well tested.");
        when (P.cycleId[i] >= 0)
            addFinding(P, path, 1, "weakness", "HIGH", "circular-dependency",
                "Part of a circular dependency with " + to_string(P.cycles[P.cycleId[i]].size() - 1) + " other file(s)",
                "Break the loop: move shared code into a third module or import inside the function that needs it.");
        when (defs >= 3 and documented * 2 < defs)
            addFinding(P, path, 1, "weakness", "LOW", "missing-docs",
                "Only " + to_string(documented) + " of " + to_string(defs) + " functions and classes have " + (isJs ? "JSDoc comments" : "docstrings"),
                isJs ? "Add short /** ... */ comments that explain what each function and class does."
                     : "Add short docstrings that explain what each function and class does.");
        for (const ImportStmt& s : f.imports)
            when (s.isFrom and !s.names.empty() and s.names[0] == "*")
                addFinding(P, path, s.line, "weakness", "LOW", "star-import",
                    "'from " + s.module + " import *' hides where names come from",
                    "Import only the names you need.");
        for (whole ln : f.bareExcept) {
            when (isJs)
                addFinding(P, path, ln, "weakness", "MEDIUM", "empty-catch",
                    "Empty catch block silently ignores errors",
                    "Handle or log the error, or rethrow it; never leave catch empty.");
            otherwise
                addFinding(P, path, ln, "weakness", "MEDIUM", "bare-except",
                    "Bare 'except:' catches every error, even ones you did not expect",
                    "Catch specific exceptions, for example 'except ValueError:'.");
        }
        for (const DeadItem& d : P.dead)
            when (d.file == path and d.kind == "file")
                addFinding(P, path, 1, "weakness", "MEDIUM", "dead-file",
                    "No other project file imports this file",
                    "Delete the file if it is no longer needed, or import it where it should be used.");
        whole dead = deadPerFile.count(path) ? deadPerFile[path] : 0;
        when (dead > 0)
            addFinding(P, path, 1, "weakness", "LOW", "dead-code",
                to_string(dead) + " unused item(s): functions, imports or unreachable code",
                "Remove the unused code (first check it is not used outside the project).", dead);

        // strengths
        when (funcCount >= 3 and maxLen <= 50 and lenSum / funcCount <= 20)
            addFinding(P, path, 1, "strength", "", "small-functions",
                "Small functions (average " + to_string(lenSum / funcCount) + " lines)", "");
        when (defs >= 3 and documented * 10 >= defs * 7)
            addFinding(P, path, 1, "strength", "", "well-documented",
                to_string(documented) + " of " + to_string(defs) + " functions and classes are documented", "");
        when (fanIn >= 1 and fanOut <= 2 and P.cycleId[i] < 0)
            addFinding(P, path, 1, "strength", "", "low-coupling",
                "Low coupling: depends on " + to_string(fanOut) + " file(s) and is reused by " + to_string(fanIn), "");
        when (funcCount >= 3 and maxDepth <= 2)
            addFinding(P, path, 1, "strength", "", "shallow-nesting",
                "Shallow nesting (deepest block level " + to_string(maxDepth) + ")", "");
        when (funcCount >= 3 and maxCx <= 5)
            addFinding(P, path, 1, "strength", "", "simple-logic",
                "Simple logic (highest complexity " + to_string(maxCx) + ")", "");
        when (f.codeLines >= 20 and dead == 0 and P.cycleId[i] < 0)
            addFinding(P, path, 1, "strength", "", "no-dead-code", "No dead code found in this file", "");
    }

    // project-level findings
    when (n >= 3 and P.cycles.empty())
        addFinding(P, "(project)", 0, "strength", "", "no-cycles", "No circular dependencies between files", "");
    for (size_t c = 0; c < P.cycles.size(); c++) {
        text list;
        for (size_t k = 0; k < P.cycles[c].size(); k++) list += (k ? ", " : "") + P.files[P.cycles[c][k]].path;
        addFinding(P, "(project)", 0, "weakness", "HIGH", "circular-dependency",
            "Circular dependency between: " + list,
            "Move shared code into a third module so the files no longer import each other.");
    }

}

