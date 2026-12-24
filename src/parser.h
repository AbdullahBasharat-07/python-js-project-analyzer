// parser.h - PHASE 2: SYNTAX ANALYSIS
// Reads the tokens of every logical line and recognises the parts we need:
// imports, function/class definitions, decorators, nesting, complexity,
// unreachable code, bare "except:", and every use of a name.
#pragma once
#include "common.h"
#include "lexer.h"

struct ImportStmt {
    whole line = 0;
    truth isFrom = no;
    whole level = 0;            // number of leading dots in a relative import
    text module;                // "a.b" (empty for "from . import x")
    listof<text> names;         // from-imports: imported names or "*"
    listof<text> bound;         // names this statement creates in the file
    text spec;                  // JavaScript: the path text written in import/require ('./a/b')
    truth isJs = no, isReexport = no, isDynamic = no;
};

// JavaScript: one name this file makes available to other files (export / module.exports)
struct JsExport {
    text name;                  // name seen from outside ("default" for the default export)
    text local;                 // name inside the file (may be empty)
    whole line = 0;
    truth reexport = no;        // export { a } from './other'
};

struct FuncInfo {
    text name, className;
    whole line = 0, endLine = 0, startIdx = 0, endIdx = 0;
    whole params = 0, bodyLines = 0, depth = 0, complexity = 1;
    truth hasDoc = no, decorated = no;
    letter scope = 'T';         // T top-level, M method, N nested
    listof<text> decorators;
};

struct ClassInfo {
    text name;
    whole line = 0, endLine = 0, startIdx = 0, endIdx = 0;
    truth hasDoc = no, decorated = no;
    letter scope = 'T';
    listof<text> decorators;
};

struct Unreach { whole line = 0, endLine = 0, count = 0; };

// evaluated path expression (for sys.path additions and non-Python resource tracking)
struct PathVal {
    truth valid = no;
    text  rel;
    truth isAbsHint = no;   // yes when anchored via __file__, no when a plain string literal
};

struct ResourceRef {
    text  ref;
    truth isAbsHint = no;
};

struct FileInfo {
    char lang = 'P';                // 'P' Python, 'J' JavaScript
    listof<Token> jtoks;            // JavaScript tokens (Python uses lex.lines)
    listof<text> src;               // source lines, used as evidence in the report
    listof<whole> docLines;         // JavaScript: lines where a /** ... */ comment ends
    listof<JsExport> exports;       // JavaScript exports
    unordered_map<text, listof<whole>> jsHits;   // JavaScript rule hits: rule id -> lines
    truth hasRequireMain = no;      // JavaScript: contains require.main === module
    text path, module, package;
    truth isInit = no, isTest = no, isEntry = no, hasMain = no, hasAll = no;
    LexResult lex;
    listof<ImportStmt> imports;
    listof<FuncInfo> funcs;
    listof<ClassInfo> classes;
    listof<Unreach> unreachable;
    listof<whole> bareExcept;
    listof<text> sysPaths;          // directories added to sys.path inside this file
    listof<ResourceRef> resourceRefs; // candidate non-Python files used by this file
    unordered_map<text, whole> useCount;     // how often each name is used in this file
    whole codeLines = 0;
};

static const unordered_set<text> kPyKeywords = {
    "False", "None", "True", "and", "as", "assert", "async", "await", "break", "class",
    "continue", "def", "del", "elif", "else", "except", "finally", "for", "from", "global",
    "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise",
    "return", "try", "while", "with", "yield"};

static const unordered_set<text> kBlockWords = {
    "if", "elif", "else", "for", "while", "try", "except", "finally", "with", "async",
    "match", "case", "def", "class"};

func parseImportStmt(const listof<Token>& tk, whole line, FileInfo& f) -> nothing {
    size_t t = 1;
    during (t < tk.size()) {
        text mod;
        during (t < tk.size() and tk[t].kind == 'N' and tk[t].val != "as") {
            mod += tk[t].val;
            t++;
            when (t < tk.size() and tk[t].val == ".") { mod += "."; t++; }
            otherwise stop;
        }
        text alias;
        when (t + 1 < tk.size() and tk[t].val == "as") { alias = tk[t + 1].val; t += 2; }
        when (!mod.empty()) {
            ImportStmt s;
            s.line = line;
            s.module = mod;
            s.bound.push_back(alias.empty() ? mod.substr(0, mod.find('.')) : alias);
            f.imports.push_back(s);
        }
        when (t < tk.size() and tk[t].val == ",") t++;
        otherwise stop;
    }
}

func parseFromStmt(const listof<Token>& tk, whole line, FileInfo& f) -> nothing {
    ImportStmt s;
    s.isFrom = yes;
    s.line = line;
    size_t t = 1;
    during (t < tk.size() and tk[t].val != "import") {
        when (tk[t].kind == 'O') {
            when (tk[t].val == "...") s.level += 3;
            elif (tk[t].val == ".") {
                when (s.module.empty()) s.level++;
                otherwise s.module += ".";
            }
        }
        elif (tk[t].kind == 'N') s.module += tk[t].val;
        t++;
    }
    t++;     // skip "import"
    during (t < tk.size()) {
        const Token& x = tk[t];
        when (x.kind == 'N') {
            text nm = x.val, bound = x.val;
            when (t + 2 < tk.size() and tk[t + 1].val == "as") { bound = tk[t + 2].val; t += 2; }
            s.names.push_back(nm);
            s.bound.push_back(bound);
        }
        elif (x.val == "*") { s.names.push_back("*"); s.bound.push_back("*"); }
        t++;
    }
    f.imports.push_back(s);
}

// nesting depth and complexity of a function body
func analyzeBody(const listof<LogicalLine>& lines, size_t from, size_t to, FuncInfo& fi) -> nothing {
    listof<whole> stk;
    for (size_t k = from; k <= to and k < lines.size(); k++) {
        const LogicalLine& L = lines[k];
        during (!stk.empty() and stk.back() >= L.indent) stk.pop_back();
        fi.depth = max(fi.depth, (whole)stk.size());
        const text first = (L.toks[0].kind == 'N' or L.toks[0].kind == 'O') ? L.toks[0].val : text();
        for (const Token& t : L.toks) {
            when (t.kind == 'N' and (t.val == "if" or t.val == "elif" or t.val == "for" or t.val == "while" or
                                     t.val == "except" or t.val == "and" or t.val == "or")) fi.complexity++;
        }
        when (kBlockWords.count(first) and L.toks.back().kind == 'O' and L.toks.back().val == ":") stk.push_back(L.indent);
    }
}

func internalUses(const listof<LogicalLine>& lines, size_t from, size_t to, const text& name) -> whole {
    whole c = 0;
    for (size_t k = from; k <= to and k < lines.size(); k++) {
        const listof<Token>& tk = lines[k].toks;
        when (!tk.empty() and tk[0].kind == 'N' and (tk[0].val == "import" or tk[0].val == "from")) skip;
        for (const Token& t : tk)
            when (t.kind == 'N' and t.val == name) c++;
    }
    give c;
}

// ---------------------------------------------------------------- path & resource extraction
func findMatchingClose(const listof<Token>& tk, size_t openIdx, size_t limit) -> size_t {
    when (openIdx >= limit or tk[openIdx].kind != 'O') give limit;
    const text& op = tk[openIdx].val;
    text cl = (op == "(") ? ")" : ((op == "[") ? "]" : "}");
    whole d = 0;
    for (size_t i = openIdx; i < limit; i++) {
        when (tk[i].kind != 'O') skip;
        when (tk[i].val == op) d++;
        elif (tk[i].val == cl) { d--; when (d == 0) give i; }
    }
    give limit;
}

func splitTopArgs(const listof<Token>& tk, size_t from, size_t to) -> listof<pair<size_t, size_t>> {
    listof<pair<size_t, size_t>> out;
    whole d = 0;
    size_t segStart = from;
    for (size_t i = from; i < to; i++) {
        when (tk[i].kind == 'O') {
            const text& v = tk[i].val;
            when (v == "(" or v == "[" or v == "{") d++;
            elif (v == ")" or v == "]" or v == "}") { when (d > 0) d--; }
            elif (d == 0 and v == ",") {
                when (i > segStart) out.push_back({segStart, i});
                segStart = i + 1;
            }
        }
    }
    when (to > segStart) out.push_back({segStart, to});
    give out;
}

func looksLikeFilePath(const text& s) -> truth {
    when (s.empty() or s.size() > 260 or contains(s, "://") or contains(s, "\n")) give no;
    when (contains(s, "/") or contains(s, "\\")) give yes;
    size_t dot = s.rfind('.');
    when (dot == text::npos or dot + 1 >= s.size()) give no;
    size_t extLen = s.size() - dot - 1;
    when (extLen < 1 or extLen > 8) give no;
    for (size_t i = dot + 1; i < s.size(); i++)
        when (!isalnum((unsigned char)s[i])) give no;
    give yes;
}

func joinPathVals(const PathVal& a, const PathVal& b, const text& fileDir) -> PathVal {
    when (!a.valid or !b.valid or b.isAbsHint) give PathVal{};
    text joined = a.rel.empty() ? b.rel : (a.rel + "/" + b.rel);
    truth esc = no;
    when (a.isAbsHint) {
        text norm = normalizePosixPath(joined, esc);
        give esc ? PathVal{} : PathVal{yes, norm, yes};
    }
    // bare string joined with another segment
    text norm = normalizePosixPath(joined, esc);
    when (!esc) give PathVal{yes, norm, no};
    // if leading ".." escaped root, try anchoring from fileDir
    text anchored = fileDir.empty() ? joined : (fileDir + "/" + joined);
    text norm2 = normalizePosixPath(anchored, esc);
    give esc ? PathVal{} : PathVal{yes, norm2, yes};
}

func evalPathExpr(const listof<Token>& tk, size_t from, size_t to,
                  const text& filePath, const text& fileDir,
                  const unordered_map<text, PathVal>& pathVars) -> PathVal {
    // strip matching outer parentheses
    during (to - from >= 2 and tk[from].kind == 'O' and tk[from].val == "(" and
            findMatchingClose(tk, from, to) == to - 1) {
        from++; to--;
    }
    when (from >= to) give PathVal{};

    when (to - from == 1) {
        when (tk[from].kind == 'S') {
            const text& v = tk[from].val;
            when (v.empty() or contains(v, "://") or contains(v, "\n")) give PathVal{};
            give PathVal{yes, v, no};
        }
        when (tk[from].kind == 'N') {
            when (tk[from].val == "__file__") give PathVal{yes, filePath, yes};
            auto it = pathVars.find(tk[from].val);
            give it != pathVars.end() ? it->second : PathVal{};
        }
        give PathVal{};
    }

    // top-level "/" path join operator (right-to-left for left-associativity)
    whole d = 0;
    for (size_t i = to; i > from; i--) {
        size_t idx = i - 1;
        when (tk[idx].kind == 'O') {
            const text& v = tk[idx].val;
            when (v == ")" or v == "]" or v == "}") d++;
            elif (v == "(" or v == "[" or v == "{") { when (d > 0) d--; }
            elif (d == 0 and v == "/") {
                PathVal L = evalPathExpr(tk, from, idx, filePath, fileDir, pathVars);
                PathVal R = evalPathExpr(tk, idx + 1, to, filePath, fileDir, pathVars);
                give joinPathVals(L, R, fileDir);
            }
        }
    }

    // trailing .parent
    when (to - from >= 3 and tk[to - 2].kind == 'O' and tk[to - 2].val == "." and tk[to - 1].kind == 'N' and tk[to - 1].val == "parent") {
        PathVal base = evalPathExpr(tk, from, to - 2, filePath, fileDir, pathVars);
        when (!base.valid) give PathVal{};
        truth esc = no;
        text b = base.isAbsHint ? base.rel : normalizePosixPath(fileDir.empty() ? base.rel : fileDir + "/" + base.rel, esc);
        when (esc) give PathVal{};
        text par = parentPosixPath(b, esc);
        give esc ? PathVal{} : PathVal{yes, par, yes};
    }

    // trailing .resolve() / .absolute()
    when (to - from >= 5 and tk[to - 1].kind == 'O' and tk[to - 1].val == ")" and
          tk[to - 2].kind == 'O' and tk[to - 2].val == "(" and
          tk[to - 3].kind == 'N' and (tk[to - 3].val == "resolve" or tk[to - 3].val == "absolute") and
          tk[to - 4].kind == 'O' and tk[to - 4].val == ".") {
        give evalPathExpr(tk, from, to - 4, filePath, fileDir, pathVars);
    }

    // trailing .parents[N]
    when (to - from >= 6 and tk[to - 1].kind == 'O' and tk[to - 1].val == "]" and
          tk[to - 2].kind == 'D' and tk[to - 3].kind == 'O' and tk[to - 3].val == "[" and
          tk[to - 4].kind == 'N' and tk[to - 4].val == "parents" and
          tk[to - 5].kind == 'O' and tk[to - 5].val == ".") {
        PathVal base = evalPathExpr(tk, from, to - 5, filePath, fileDir, pathVars);
        when (!base.valid) give PathVal{};
        for (letter ch : tk[to - 2].val) when (!isdigit((unsigned char)ch)) give PathVal{};
        whole steps = 0;
        try { steps = to_int(tk[to - 2].val); } catch (...) { give PathVal{}; }
        when (steps < 0 or steps > 20) give PathVal{};
        truth esc = no;
        text cur = base.isAbsHint ? base.rel : normalizePosixPath(fileDir.empty() ? base.rel : fileDir + "/" + base.rel, esc);
        when (esc) give PathVal{};
        for (whole k = 0; k <= steps; k++) {
            cur = parentPosixPath(cur, esc);
            when (esc) give PathVal{};
        }
        give PathVal{yes, cur, yes};
    }

    // top-level call: name(.name)*(args)
    when (tk[to - 1].kind == 'O' and tk[to - 1].val == ")" and tk[from].kind == 'N') {
        size_t pos = from;
        text full, last;
        during (pos < to and tk[pos].kind == 'N') {
            last = tk[pos].val;
            full += last;
            pos++;
            when (pos < to and tk[pos].kind == 'O' and tk[pos].val == ".") { full += "."; pos++; }
            otherwise stop;
        }
        when (pos < to and tk[pos].kind == 'O' and tk[pos].val == "(" and findMatchingClose(tk, pos, to) == to - 1) {
            auto args = splitTopArgs(tk, pos + 1, to - 1);
            when ((last == "str" or last == "fspath" or last == "abspath" or last == "realpath") and args.size() == 1)
                give evalPathExpr(tk, args[0].first, args[0].second, filePath, fileDir, pathVars);
            when (last == "dirname" and args.size() == 1) {
                PathVal inner = evalPathExpr(tk, args[0].first, args[0].second, filePath, fileDir, pathVars);
                when (!inner.valid) give PathVal{};
                truth esc = no;
                text b = inner.isAbsHint ? inner.rel : normalizePosixPath(fileDir.empty() ? inner.rel : fileDir + "/" + inner.rel, esc);
                when (esc) give PathVal{};
                text par = parentPosixPath(b, esc);
                give esc ? PathVal{} : PathVal{yes, par, yes};
            }
            when (last == "Path" or last == "PurePath" or last == "PurePosixPath" or last == "PureWindowsPath") {
                when (args.empty()) give PathVal{yes, "", no};
                PathVal cur = evalPathExpr(tk, args[0].first, args[0].second, filePath, fileDir, pathVars);
                for (size_t a = 1; a < args.size() and cur.valid; a++)
                    cur = joinPathVals(cur, evalPathExpr(tk, args[a].first, args[a].second, filePath, fileDir, pathVars), fileDir);
                give cur;
            }
            when ((full == "os.path.join" or full == "posixpath.join" or full == "ntpath.join") and !args.empty()) {
                PathVal cur = evalPathExpr(tk, args[0].first, args[0].second, filePath, fileDir, pathVars);
                for (size_t a = 1; a < args.size() and cur.valid; a++)
                    cur = joinPathVals(cur, evalPathExpr(tk, args[a].first, args[a].second, filePath, fileDir, pathVars), fileDir);
                give cur;
            }
        }
    }

    give PathVal{};
}

func addUniqueText(listof<text>& dst, const text& val) -> nothing {
    when (!has(dst, val)) dst.push_back(val);
}

func addSysPathVal(FileInfo& f, const text& fileDir, const PathVal& pv) -> nothing {
    when (!pv.valid) give;
    truth esc = no;
    when (pv.isAbsHint) {
        text norm = normalizePosixPath(pv.rel, esc);
        when (!esc) addUniqueText(f.sysPaths, norm);
        give;
    }
    // bare string: try relative to fileDir, and also relative to project root if not starting with "."
    text relNorm = normalizePosixPath(fileDir.empty() ? pv.rel : fileDir + "/" + pv.rel, esc);
    when (!esc) addUniqueText(f.sysPaths, relNorm);
    when (!startswith(pv.rel, ".")) {
        text rootNorm = normalizePosixPath(pv.rel, esc);
        when (!esc) addUniqueText(f.sysPaths, rootNorm);
    }
}

func addResourceCandidate(FileInfo& f, const PathVal& pv) -> nothing {
    when (!pv.valid or pv.rel.empty()) give;
    f.resourceRefs.push_back(ResourceRef{pv.rel, pv.isAbsHint});
}

func extractSysPathsAndResources(const listof<Token>& tk, FileInfo& f, const text& fileDir,
                                  unordered_map<text, PathVal>& pathVars) -> nothing {
    // 1. track simple variable assignments: VAR = <path expr>
    when (tk.size() >= 3 and tk[0].kind == 'N' and tk[1].kind == 'O' and tk[1].val == "=") {
        PathVal pv = evalPathExpr(tk, 2, tk.size(), f.path, fileDir, pathVars);
        when (pv.valid) pathVars[tk[0].val] = pv;
    }

    // 2. detect sys.path modifications (append / insert / extend / += / =)
    for (size_t i = 0; i < tk.size(); i++) {
        truth isSysPath = (i + 2 < tk.size() and tk[i].kind == 'N' and tk[i].val == "sys" and
                           tk[i + 1].kind == 'O' and tk[i + 1].val == "." and
                           tk[i + 2].kind == 'N' and tk[i + 2].val == "path");
        when (!isSysPath) skip;
        size_t p = i + 3;
        when (p + 2 < tk.size() and tk[p].kind == 'O' and tk[p].val == "." and tk[p + 1].kind == 'N' and tk[p + 2].val == "(") {
            const text& method = tk[p + 1].val;
            size_t cl = findMatchingClose(tk, p + 2, tk.size());
            auto args = splitTopArgs(tk, p + 3, cl);
            when (method == "append" and args.size() >= 1)
                addSysPathVal(f, fileDir, evalPathExpr(tk, args[0].first, args[0].second, f.path, fileDir, pathVars));
            elif (method == "insert" and args.size() >= 2)
                addSysPathVal(f, fileDir, evalPathExpr(tk, args[1].first, args[1].second, f.path, fileDir, pathVars));
            elif (method == "extend" and args.size() >= 1) {
                size_t a0 = args[0].first, a1 = args[0].second;
                when (a1 - a0 >= 2 and tk[a0].kind == 'O' and (tk[a0].val == "[" or tk[a0].val == "(")) {
                    for (auto elem : splitTopArgs(tk, a0 + 1, findMatchingClose(tk, a0, a1)))
                        addSysPathVal(f, fileDir, evalPathExpr(tk, elem.first, elem.second, f.path, fileDir, pathVars));
                }
            }
        } elif (p + 1 < tk.size() and tk[p].kind == 'O' and (tk[p].val == "+=" or tk[p].val == "=") and
                tk[p + 1].kind == 'O' and tk[p + 1].val == "[") {
            size_t cl = findMatchingClose(tk, p + 1, tk.size());
            for (auto elem : splitTopArgs(tk, p + 2, cl))
                addSysPathVal(f, fileDir, evalPathExpr(tk, elem.first, elem.second, f.path, fileDir, pathVars));
        }
    }

    // 3. detect non-Python file references inside file/process/library/helper calls
    static const unordered_set<text> kFileCalls = {
        "open", "Path", "PurePath", "PurePosixPath", "PureWindowsPath",
        "read_csv", "read_json", "read_excel", "read_html", "read_yaml", "read_sql", "read_parquet", "read_xml", "read_table", "read_fwf",
        "to_csv", "to_json", "to_html", "to_excel",
        "load", "safe_load", "full_load", "fileConfig", "dictConfig", "load_dotenv", "dotenv_values",
        "render_template", "get_template", "Template", "select_template",
        "connect", "executescript",
        "run", "Popen", "call", "check_call", "check_output", "getoutput", "getstatusoutput", "system", "popen",
        "CDLL", "WinDLL", "OleDLL", "PyDLL", "LoadLibrary", "find_library",
        "read_text", "read_bytes", "write_text", "write_bytes", "read", "parse"
    };
    static const unordered_set<text> kShellCalls = {
        "run", "Popen", "call", "check_call", "check_output", "getoutput", "getstatusoutput", "system", "popen"
    };
    static const unordered_set<text> kReceiverFileMethods = {
        "open", "read_text", "read_bytes", "write_text", "write_bytes"
    };
    static const unordered_set<text> kIgnoreCalls = {
        "print", "log", "debug", "info", "warning", "warn", "error", "exception", "critical",
        "format", "join", "split", "strip", "lstrip", "rstrip", "replace", "startswith", "endswith",
        "lower", "upper", "match", "search", "compile", "sub", "findall", "getenv", "get"
    };

    for (size_t i = 0; i + 1 < tk.size(); i++) {
        when (!(tk[i].kind == 'N' and tk[i + 1].kind == 'O' and tk[i + 1].val == "(")) skip;
        const text& callee = tk[i].val;
        size_t cl = findMatchingClose(tk, i + 1, tk.size());

        // handle <path_expr>.read_text() / .open() / .read_bytes()
        when (i >= 2 and tk[i - 1].kind == 'O' and tk[i - 1].val == "." and kReceiverFileMethods.count(callee)) {
            size_t recvStart = i - 1;
            whole d = 0;
            during (recvStart > 0) {
                const Token& prev = tk[recvStart - 1];
                when (prev.kind == 'O') {
                    when (prev.val == ")" or prev.val == "]" or prev.val == "}") d++;
                    elif (prev.val == "(" or prev.val == "[" or prev.val == "{") {
                        when (d == 0) stop;
                        d--;
                    } elif (d == 0 and (prev.val == "=" or prev.val == "," or prev.val == ":" or prev.val == ";")) stop;
                } elif (d == 0 and prev.kind == 'N' and kPyKeywords.count(prev.val)) stop;
                recvStart--;
            }
            addResourceCandidate(f, evalPathExpr(tk, recvStart, i - 1, f.path, fileDir, pathVars));
        }

        truth isFileCall = kFileCalls.count(callee) > 0;
        when (!isFileCall and kIgnoreCalls.count(callee)) skip;
        truth isShell = kShellCalls.count(callee) > 0;

        auto inspectRange = [&](size_t a, size_t b) {
            PathVal pv = evalPathExpr(tk, a, b, f.path, fileDir, pathVars);
            when (pv.valid) {
                when (isFileCall or pv.isAbsHint or (b - a == 1 and tk[a].kind == 'N') or looksLikeFilePath(pv.rel))
                    addResourceCandidate(f, pv);
            }
            // shell commands like "sh scripts/run.sh --flag"
            when (isShell) {
                for (size_t k = a; k < b; k++) {
                    when (tk[k].kind == 'S' and contains(tk[k].val, " ")) {
                        for (const text& w : words(tk[k].val))
                            when (looksLikeFilePath(w)) addResourceCandidate(f, PathVal{yes, w, no});
                    }
                }
            }
        };

        for (auto arg : splitTopArgs(tk, i + 2, cl)) {
            size_t a = arg.first, b = arg.second;
            when (b - a >= 2 and tk[a].kind == 'O' and (tk[a].val == "[" or tk[a].val == "(") and
                  findMatchingClose(tk, a, b) == b - 1) {
                for (auto elem : splitTopArgs(tk, a + 1, b - 1)) inspectRange(elem.first, elem.second);
            } otherwise {
                inspectRange(a, b);
            }
        }
    }
}

func parseFile(FileInfo& f) -> nothing {
    const listof<LogicalLine>& lines = f.lex.lines;
    size_t n = lines.size();
    f.codeLines = (whole)n;
    text fileDir = dirOf(f.path);
    unordered_map<text, PathVal> pathVars;

    struct Scope { whole indent; letter kind; text name; };
    listof<Scope> scopes;
    truth pendingDeco = no;
    listof<text> pendingNames;

    for (size_t i = 0; i < n; i++) {
        const LogicalLine& L = lines[i];
        const listof<Token>& tk = L.toks;
        const text first = (tk[0].kind == 'N' or tk[0].kind == 'O') ? tk[0].val : text();

        during (!scopes.empty() and scopes.back().indent >= L.indent) scopes.pop_back();

        size_t k0 = 0;
        when (first == "async" and tk.size() > 1 and tk[1].kind == 'N' and tk[1].val == "def") k0 = 1;
        truth isDef = ((k0 == 1 or tk[0].kind == 'N') and tk[k0].val == "def" and tk.size() > k0 + 1 and tk[k0 + 1].kind == 'N');
        truth isClass = (first == "class" and tk.size() > 1 and tk[1].kind == 'N');
        truth isImport = (first == "import" or first == "from");

        // count every use of a name
        when (!isImport) {
            for (size_t t = 0; t < tk.size(); t++) {
                when (tk[t].kind != 'N' or kPyKeywords.count(tk[t].val)) skip;
                when (isDef and t == k0 + 1) skip;
                when (isClass and t == 1) skip;
                f.useCount[tk[t].val]++;
            }
        }

        // decorators
        when (first == "@") {
            text dotted;
            for (size_t t = 1; t < tk.size(); t++) {
                when (tk[t].kind == 'N' or (tk[t].kind == 'O' and tk[t].val == ".")) dotted += tk[t].val;
                otherwise stop;
            }
            pendingDeco = yes;
            pendingNames.push_back(dotted);
            skip;
        }

        when (isImport) {
            when (first == "import") parseImportStmt(tk, L.line, f);
            otherwise parseFromStmt(tk, L.line, f);
            pendingDeco = no; pendingNames.clear();
            skip;
        }

        // skip standalone docstrings from path/resource scanning
        when (!(tk.size() == 1 and tk[0].kind == 'S'))
            extractSysPathsAndResources(tk, f, fileDir, pathVars);

        when (isDef or isClass) {
            size_t j = i + 1;
            during (j < n and lines[j].indent > L.indent) j++;
            size_t endIdx = j - 1;
            truth hasDoc = (endIdx > i and lines[i + 1].toks.size() == 1 and lines[i + 1].toks[0].kind == 'S');
            letter scope = 'T';
            text className;
            when (!scopes.empty()) {
                when (scopes.back().kind == 'C' and isDef) { scope = 'M'; className = scopes.back().name; }
                otherwise scope = 'N';
            }
            when (isDef) {
                FuncInfo fi;
                fi.name = tk[k0 + 1].val;
                fi.className = className;
                fi.line = L.line;
                fi.startIdx = (whole)i;
                fi.endIdx = (whole)endIdx;
                fi.endLine = lines[endIdx].endLine;
                fi.bodyLines = fi.endLine - fi.line + 1;
                fi.hasDoc = hasDoc;
                fi.scope = scope;
                fi.decorated = pendingDeco;
                fi.decorators = pendingNames;
                // count parameters
                size_t p = k0 + 2;
                when (p < tk.size() and tk[p].kind == 'O' and tk[p].val == "(") {
                    whole d = 0, idx = 0, cnt = 0;
                    truth firstIsSelf = no;
                    listof<text> cur;
                    auto flush = [&]() {
                        when (!cur.empty() and !(cur.size() == 1 and (cur[0] == "*" or cur[0] == "/"))) {
                            cnt++;
                            when (idx == 0 and (cur[0] == "self" or cur[0] == "cls")) firstIsSelf = yes;
                        }
                        when (!cur.empty()) idx++;
                        cur.clear();
                    };
                    for (size_t t = p; t < tk.size(); t++) {
                        const text& v = tk[t].val;
                        when (tk[t].kind == 'O' and (v == "(" or v == "[" or v == "{")) { d++; when (d == 1) skip; }
                        when (tk[t].kind == 'O' and (v == ")" or v == "]" or v == "}")) {
                            d--;
                            when (d == 0) { flush(); stop; }
                        }
                        when (d == 1 and tk[t].kind == 'O' and v == ",") { flush(); skip; }
                        cur.push_back(v);
                    }
                    fi.params = cnt - (firstIsSelf ? 1 : 0);
                }
                when (endIdx > i) analyzeBody(lines, i + 1, endIdx, fi);
                f.funcs.push_back(fi);
                scopes.push_back(Scope{L.indent, 'F', fi.name});
            } otherwise {
                ClassInfo ci;
                ci.name = tk[1].val;
                ci.line = L.line;
                ci.startIdx = (whole)i;
                ci.endIdx = (whole)endIdx;
                ci.endLine = lines[endIdx].endLine;
                ci.hasDoc = hasDoc;
                ci.scope = scope;
                ci.decorated = pendingDeco;
                ci.decorators = pendingNames;
                f.classes.push_back(ci);
                scopes.push_back(Scope{L.indent, 'C', ci.name});
            }
            pendingDeco = no; pendingNames.clear();
            skip;
        }

        pendingDeco = no; pendingNames.clear();

        when (first == "except" and tk.size() >= 2 and tk[1].kind == 'O' and tk[1].val == ":") f.bareExcept.push_back(L.line);
        when (first == "if" and tk.size() >= 4 and tk[1].kind == 'N' and tk[1].val == "__name__") f.hasMain = yes;
        when (first == "__all__") f.hasAll = yes;

        // code after return / raise / break / continue in the same block can never run
        when (first == "return" or first == "raise" or first == "break" or first == "continue") {
            size_t j = i + 1;
            Unreach u;
            during (j < n and lines[j].indent >= L.indent) {
                when (u.count == 0) u.line = lines[j].line;
                u.count++;
                u.endLine = lines[j].endLine;
                j++;
            }
            when (u.count > 0) f.unreachable.push_back(u);
        }
    }
}
