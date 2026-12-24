// parser_js.h - PHASE 2 for JavaScript: SYNTAX ANALYSIS
// Reads the JavaScript tokens and recognises what the analysis needs, and stores it in the same
// FileInfo structure the Python parser uses:
//   imports (import / require / import()), exports (export / module.exports), functions
//   (declarations, arrows, methods), classes, nesting depth, complexity, unreachable code,
//   empty catch blocks, risky calls (eval, innerHTML, ...), and every use of a name.
// The parser is hand written and works on patterns, so unusual syntax can be missed.
#pragma once
#include "common.h"
#include "lexer_js.h"
#include "parser.h"

static const unordered_set<text> kJsKeywords = {
    "break", "case", "catch", "class", "const", "continue", "debugger", "default", "delete", "do", "else",
    "export", "extends", "finally", "for", "function", "if", "import", "in", "instanceof", "let", "new",
    "return", "static", "super", "switch", "this", "throw", "try", "typeof", "var", "void", "while", "with",
    "yield", "async", "await", "of", "null", "true", "false", "undefined"};

static const unordered_set<text> kJsControlWords = {"if", "for", "while", "switch", "catch", "with"};

// calls that open, read, write or start a file: their path arguments are file references
static const unordered_set<text> kJsFileCalls = {
    "readFileSync", "readFile", "createReadStream", "createWriteStream", "writeFileSync", "writeFile", "appendFile",
    "appendFileSync", "copyFile", "copyFileSync", "existsSync", "statSync", "readJsonSync", "readJSON", "sendFile",
    "fetch", "render", "fork", "spawn", "spawnSync", "exec", "execSync", "execFile", "execFileSync", "Worker",
    "importScripts", "loadFile", "open", "readdirSync"};
static const unordered_set<text> kJsShellCalls = {"spawn", "spawnSync", "exec", "execSync", "execFile", "execFileSync", "fork"};

// ---------------------------------------------------------------- small helpers
// for every bracket token, the index of its partner (or -1)
func jsMatchBrackets(const listof<Token>& tk) -> listof<whole> {
    listof<whole> match(tk.size(), -1), stk;
    for (size_t i = 0; i < tk.size(); i++) {
        when (tk[i].kind != 'O') skip;
        const text& v = tk[i].val;
        when (v == "(" or v == "[" or v == "{") stk.push_back((whole)i);
        elif (v == ")" or v == "]" or v == "}") {
            when (stk.empty()) skip;
            match[stk.back()] = (whole)i;
            match[i] = stk.back();
            stk.pop_back();
        }
    }
    give match;
}

func jsIs(const listof<Token>& tk, size_t i, const char* v) -> truth {
    give i < tk.size() and (tk[i].kind == 'O' or tk[i].kind == 'N') and tk[i].val == v;
}

// end of an expression that is not wrapped in braces (arrow body, "return x"): last token index
func jsExprEnd(const listof<Token>& tk, const listof<whole>& match, size_t from) -> size_t {
    size_t t = from;
    during (t < tk.size()) {
        when (tk[t].kind == 'O') {
            const text& v = tk[t].val;
            when (v == "(" or v == "[" or v == "{") { when (match[t] > (whole)t) { t = match[t]; } otherwise give tk.size() - 1; }
            elif (v == ";" or v == "," or v == ")" or v == "]" or v == "}") give t > from ? t - 1 : from;
        }
        when (t + 1 >= tk.size()) give t;
        const Token& cur = tk[t];
        const Token& nxt = tk[t + 1];
        truth continues = cur.kind == 'O' and !(cur.val == ")" or cur.val == "]" or cur.val == "}" or cur.val == "++" or cur.val == "--");
        when (nxt.kind == 'O' and (nxt.val == "." or nxt.val == "?." or nxt.val == "+" or nxt.val == "-" or nxt.val == "*" or
                                   nxt.val == "/" or nxt.val == "&&" or nxt.val == "||" or nxt.val == "??" or nxt.val == "?" or
                                   nxt.val == ":" or nxt.val == "(" or nxt.val == "[" or nxt.val == "=" or nxt.val == "===" or nxt.val == "==")) continues = yes;
        when (nxt.line > cur.line and !continues) give t;
        t++;
    }
    give tk.size() - 1;
}

// counts the parameters between "(" at openIdx and its partner
func jsCountParams(const listof<Token>& tk, const listof<whole>& match, size_t openIdx) -> whole {
    whole close = match[openIdx];
    when (close < 0 or (size_t)close <= openIdx + 1) give 0;
    whole cnt = 0, depth = 0;
    truth any = no;
    for (size_t t = openIdx + 1; t < (size_t)close; t++) {
        const Token& x = tk[t];
        when (x.kind == 'O') {
            when (x.val == "(" or x.val == "[" or x.val == "{") depth++;
            elif (x.val == ")" or x.val == "]" or x.val == "}") depth--;
            elif (depth == 0 and x.val == ",") { when (any) cnt++; any = no; skip; }
        }
        any = yes;
    }
    when (any) cnt++;
    give cnt;
}

// nesting depth and complexity of a function body (token range from..to, both braces included)
func jsAnalyzeBody(const listof<Token>& tk, const listof<whole>& match, size_t from, size_t to, FuncInfo& fi) -> nothing {
    listof<truth> stk;
    whole open = 0;
    for (size_t t = from; t <= to and t < tk.size(); t++) {
        const Token& x = tk[t];
        when (x.kind == 'N') {
            when (x.val == "if" or x.val == "for" or x.val == "while" or x.val == "case" or x.val == "catch") fi.complexity++;
            skip;
        }
        when (x.kind != 'O') skip;
        when (x.val == "&&" or x.val == "||" or x.val == "??" or x.val == "?") fi.complexity++;
        elif (x.val == "{") {
            truth control = no;
            when (t > 0 and tk[t - 1].kind == 'O' and tk[t - 1].val == ")" and match[t - 1] > 0) {
                const Token& before = tk[match[t - 1] - 1];
                control = before.kind == 'N' and kJsControlWords.count(before.val) > 0;
            }
            elif (t > 0 and tk[t - 1].kind == 'N' and (tk[t - 1].val == "else" or tk[t - 1].val == "try" or tk[t - 1].val == "finally" or tk[t - 1].val == "do")) control = yes;
            stk.push_back(control);
            when (control) open++;
            when (t != from) fi.depth = max(fi.depth, open - 0);
        } elif (x.val == "}") {
            when (!stk.empty()) { when (stk.back()) open--; stk.pop_back(); }
        }
    }
}

func jsHasDoc(const JsLex& lx, whole line) -> truth {
    for (whole d : lx.docEndLines) when (d >= line - 2 and d <= line) give yes;
    give no;
}

func jsUses(const listof<Token>& tk, size_t from, size_t to, const text& name) -> whole {
    whole c = 0;
    for (size_t t = from; t <= to and t < tk.size(); t++) when (tk[t].kind == 'N' and tk[t].val == name) c++;
    give c;
}

// ---------------------------------------------------------------- file path expressions (path.join(__dirname, 'x'))
func jsEvalPathArg(const listof<Token>& tk, const listof<whole>& match, size_t from, size_t to, const FileInfo& f, PathVal& out) -> truth {
    when (from >= to) give no;
    when (to - from == 1) {
        when (tk[from].kind == 'S') { out = PathVal{yes, tk[from].val, no}; give !tk[from].val.empty(); }
        when (tk[from].kind == 'N' and tk[from].val == "__dirname") { out = PathVal{yes, dirOf(f.path), yes}; give yes; }
        when (tk[from].kind == 'N' and tk[from].val == "__filename") { out = PathVal{yes, f.path, yes}; give yes; }
        give no;
    }
    // process.cwd()
    when (to - from >= 5 and jsIs(tk, from, "process") and jsIs(tk, from + 2, "cwd")) { out = PathVal{yes, "", yes}; give yes; }
    // path.dirname(__filename) / dirname(x)
    for (size_t t = from; t < to; t++) {
        when (tk[t].kind == 'N' and tk[t].val == "dirname" and jsIs(tk, t + 1, "(") and match[t + 1] == (whole)to - 1) {
            PathVal inner;
            when (!jsEvalPathArg(tk, match, t + 2, to - 1, f, inner) or !inner.valid) give no;
            out = PathVal{yes, dirOf(inner.rel), inner.isAbsHint};
            give yes;
        }
        when (tk[t].kind == 'N' and (tk[t].val == "join" or tk[t].val == "resolve") and jsIs(tk, t + 1, "(") and match[t + 1] == (whole)to - 1) {
            // collect the segments
            text joined;
            truth abs = no, first = yes;
            size_t a = t + 2, e = to - 1, segStart = a;
            whole depth = 0;
            for (size_t k = a; k <= e; k++) {
                truth atEnd = (k == e);
                when (!atEnd and tk[k].kind == 'O') {
                    when (tk[k].val == "(" or tk[k].val == "[" or tk[k].val == "{") depth++;
                    elif (tk[k].val == ")" or tk[k].val == "]" or tk[k].val == "}") depth--;
                }
                when (atEnd or (depth == 0 and tk[k].kind == 'O' and tk[k].val == ",")) {
                    PathVal seg;
                    when (k > segStart) {
                        when (!jsEvalPathArg(tk, match, segStart, k, f, seg)) give no;
                        when (first) { abs = seg.isAbsHint; first = no; joined = seg.rel; }
                        elif (seg.isAbsHint and tk[t].val == "resolve") { joined = seg.rel; abs = yes; }
                        otherwise joined = joined.empty() ? seg.rel : joined + "/" + seg.rel;
                    }
                    segStart = k + 1;
                }
            }
            truth esc = no;
            text norm = normalizePosixPath(joined, esc);
            when (esc) give no;
            out = PathVal{yes, norm, abs};
            give yes;
        }
    }
    give no;
}

// ---------------------------------------------------------------- the parser
func parseJsFile(FileInfo& f) -> nothing {
    const listof<Token>& tk = f.jtoks;
    size_t n = tk.size();
    listof<whole> match = jsMatchBrackets(tk);
    JsLex lxView;
    lxView.docEndLines = f.docLines;
    listof<truth> noUse(n, no);         // tokens that are declarations / import / export lists, not uses
    text fileDir = dirOf(f.path);

    struct Frame { size_t close; letter kind; text name; };   // F function body, C class body, B other block
    listof<Frame> frames;
    auto hit = [&](const text& rule, whole line) { f.jsHits[rule].push_back(line); };
    auto inFunction = [&]() { for (const Frame& fr : frames) when (fr.kind == 'F') give yes; give no; };
    auto scopeNow = [&]() -> letter {
        when (inFunction()) give 'N';
        when (!frames.empty() and frames.back().kind == 'C') give 'M';
        give 'T';
    };
    auto className = [&]() -> text { when (!frames.empty() and frames.back().kind == 'C') give frames.back().name; give text(); };

    // adds a function record and returns its index; body is the token range [bodyFrom, bodyTo]
    auto addFunc = [&](const text& name, size_t declIdx, size_t bodyFrom, size_t bodyTo, size_t paramOpen, truth exported) -> size_t {
        FuncInfo fi;
        fi.name = name;
        fi.className = className();
        fi.line = tk[declIdx].line;
        fi.startIdx = (whole)bodyFrom;
        fi.endIdx = (whole)bodyTo;
        fi.endLine = tk[min(bodyTo, n - 1)].line;
        fi.bodyLines = fi.endLine - fi.line + 1;
        fi.params = paramOpen < n ? jsCountParams(tk, match, paramOpen) : 0;
        fi.hasDoc = jsHasDoc(lxView, fi.line);
        fi.scope = scopeNow();
        when (tk[bodyFrom].kind == 'O' and tk[bodyFrom].val == "{") jsAnalyzeBody(tk, match, bodyFrom, bodyTo, fi);
        f.funcs.push_back(fi);
        when (exported and fi.scope == 'T') f.exports.push_back(JsExport{name, name, fi.line, no});
        give f.funcs.size() - 1;
    };

    // parses  (params) => body  |  ident => body  |  function (...) {...}  starting at token j.
    // returns true when a function was found; fills the body range and the "(" index.
    auto parseFuncValue = [&](size_t j, size_t& bodyFrom, size_t& bodyTo, size_t& paramOpen, size_t& afterIdx) -> truth {
        when (jsIs(tk, j, "async")) j++;
        when (jsIs(tk, j, "function")) {
            size_t p = j + 1;
            when (jsIs(tk, p, "*")) p++;
            when (p < n and tk[p].kind == 'N' and !jsIs(tk, p, "(")) p++;
            when (!jsIs(tk, p, "(") or match[p] < 0) give no;
            size_t b = match[p] + 1;
            when (!jsIs(tk, b, "{") or match[b] < 0) give no;
            paramOpen = p; bodyFrom = b; bodyTo = match[b]; afterIdx = bodyTo;
            give yes;
        }
        size_t arrowAt = 0;
        when (jsIs(tk, j, "(") and match[j] > 0 and jsIs(tk, match[j] + 1, "=>")) { paramOpen = j; arrowAt = match[j] + 1; }
        elif (j < n and tk[j].kind == 'N' and !kJsKeywords.count(tk[j].val) and jsIs(tk, j + 1, "=>")) { paramOpen = n; arrowAt = j + 1; }
        otherwise give no;
        size_t b = arrowAt + 1;
        when (b >= n) give no;
        when (jsIs(tk, b, "{") and match[b] > 0) { bodyFrom = b; bodyTo = match[b]; afterIdx = bodyTo; }
        otherwise { bodyFrom = b; bodyTo = jsExprEnd(tk, match, b); afterIdx = bodyTo; }
        give yes;
    };

    auto addImport = [&](const text& spec, const listof<text>& names, const listof<text>& bound, whole line, truth reexport, truth dynamic) {
        ImportStmt s;
        s.isJs = yes; s.spec = spec; s.module = spec; s.line = line;
        s.names = names; s.bound = bound; s.isReexport = reexport; s.isDynamic = dynamic;
        f.imports.push_back(s);
    };

    // parses the names of  { a, b as c, default as d }  between open..close  ->  imported names + local names
    auto parseNameList = [&](size_t open, size_t close, listof<text>& imported, listof<text>& local) {
        for (size_t t = open + 1; t < close; t++) {
            when (tk[t].kind != 'N') skip;
            text a = tk[t].val, b = a;
            when (jsIs(tk, t + 1, "as") and t + 2 < close + 1 and tk[t + 2].kind == 'N') { b = tk[t + 2].val; t += 2; }
            elif (jsIs(tk, t + 1, ":") and t + 2 < close + 1 and tk[t + 2].kind == 'N') { b = tk[t + 2].val; t += 2; }
            imported.push_back(a);
            local.push_back(b);
            // skip default values:  { a = 5 }
            when (jsIs(tk, t + 1, "=")) {
                whole d = 0;
                size_t k = t + 2;
                for (; k < close; k++) {
                    when (tk[k].kind == 'O' and (tk[k].val == "(" or tk[k].val == "[" or tk[k].val == "{")) d++;
                    elif (tk[k].kind == 'O' and (tk[k].val == ")" or tk[k].val == "]" or tk[k].val == "}")) d--;
                    elif (d == 0 and tk[k].kind == 'O' and tk[k].val == ",") { stop; }
                }
                t = k;
            }
        }
    };

    for (size_t i = 0; i < n; i++) {
        during (!frames.empty() and i > frames.back().close) frames.pop_back();
        const Token& x = tk[i];
        truth stmtStart = (i == 0 or jsIs(tk, i - 1, ";") or jsIs(tk, i - 1, "{") or jsIs(tk, i - 1, "}") or tk[i - 1].line < x.line);
        truth afterDot = (i > 0 and (jsIs(tk, i - 1, ".") or jsIs(tk, i - 1, "?.")));

        // ---- rule hits
        when (x.kind == 'O' and (x.val == "==" or x.val == "!=")) hit("loose-equality", x.line);
        when (x.kind == 'N' and !afterDot) {
            when (x.val == "var") hit("no-var", x.line);
            elif (x.val == "debugger") hit("debugger", x.line);
            elif (x.val == "eval" and jsIs(tk, i + 1, "(")) hit("eval-use", x.line);
            elif (x.val == "Function" and i > 0 and jsIs(tk, i - 1, "new") and jsIs(tk, i + 1, "(")) hit("eval-use", x.line);
            elif (x.val == "console" and jsIs(tk, i + 1, ".") and i + 2 < n and (tk[i + 2].val == "log" or tk[i + 2].val == "debug")) hit("console-log", x.line);
            elif (x.val == "document" and jsIs(tk, i + 1, ".") and i + 2 < n and tk[i + 2].val == "write") hit("document-write", x.line);
        }
        when (x.kind == 'N' and x.val == "innerHTML" and (jsIs(tk, i + 1, "=") or jsIs(tk, i + 1, "+="))) hit("inner-html", x.line);
        when (x.kind == 'N' and x.val == "require" and jsIs(tk, i + 1, ".") and jsIs(tk, i + 2, "main") and jsIs(tk, i + 3, "===")) f.hasRequireMain = yes;

        // ---- empty catch block:  catch (e) { }   or   catch { }
        when (x.kind == 'N' and x.val == "catch" and !afterDot) {
            size_t b = i + 1;
            when (jsIs(tk, b, "(") and match[b] > 0) b = match[b] + 1;
            when (jsIs(tk, b, "{") and match[b] == (whole)b + 1) f.bareExcept.push_back(x.line);
        }

        // ---- unreachable code after return / throw / break / continue
        when (x.kind == 'N' and !afterDot and (x.val == "return" or x.val == "throw" or x.val == "break" or x.val == "continue") and
              (i == 0 or jsIs(tk, i - 1, ";") or jsIs(tk, i - 1, "{") or jsIs(tk, i - 1, "}"))) {
            size_t e = jsExprEnd(tk, match, i);
            when (e + 1 < n and jsIs(tk, e + 1, ";")) e++;
            size_t nx = e + 1;
            truth hoisted = nx < n and tk[nx].kind == 'N' and (tk[nx].val == "function" or tk[nx].val == "class" or tk[nx].val == "async");
            when (nx < n and !hoisted and !jsIs(tk, nx, "}") and !jsIs(tk, nx, "case") and !jsIs(tk, nx, "default") and !jsIs(tk, nx, "else") and !jsIs(tk, nx, ")")) {
                Unreach u;
                u.line = tk[nx].line;
                size_t t = nx, last = nx;
                whole depth = 0;
                for (; t < n; t++) {
                    when (tk[t].kind == 'O') {
                        when (tk[t].val == "(" or tk[t].val == "[" or tk[t].val == "{") depth++;
                        elif (tk[t].val == ")" or tk[t].val == "]" or tk[t].val == "}") { when (depth == 0) stop; depth--; }
                        elif (depth == 0 and tk[t].val == ";") u.count++;
                    }
                    when (depth == 0 and tk[t].kind == 'N' and (tk[t].val == "case" or tk[t].val == "default")) stop;
                    last = t;
                }
                when (u.count == 0) u.count = 1;
                u.endLine = tk[last].line;
                f.unreachable.push_back(u);
            }
        }

        // ---- ES module: import ... from '...'
        when (x.kind == 'N' and x.val == "import" and !afterDot and stmtStart and !jsIs(tk, i + 1, "(") and !jsIs(tk, i + 1, ".")) {
            size_t t = i + 1, stmtEnd = i;
            listof<text> names, bound;
            when (t < n and tk[t].kind == 'S') {                    // import './side-effect.js'
                addImport(tk[t].val, {}, {}, x.line, no, no);
                stmtEnd = t;
            } otherwise {
                during (t < n and !(tk[t].kind == 'N' and tk[t].val == "from") and !(tk[t].kind == 'S')) {
                    when (tk[t].kind == 'N' and tk[t].val != "type") { names.push_back("default"); bound.push_back(tk[t].val); }
                    elif (jsIs(tk, t, "*") and jsIs(tk, t + 1, "as") and t + 2 < n) { names.push_back("*"); bound.push_back(tk[t + 2].val); t += 2; }
                    elif (jsIs(tk, t, "{") and match[t] > 0) { parseNameList(t, match[t], names, bound); t = match[t]; }
                    t++;
                }
                when (t < n and tk[t].kind == 'N' and tk[t].val == "from") t++;
                when (t < n and tk[t].kind == 'S') { addImport(tk[t].val, names, bound, x.line, no, no); stmtEnd = t; }
                otherwise stmtEnd = t;
            }
            for (size_t k = i; k <= stmtEnd and k < n; k++) noUse[k] = yes;
            i = stmtEnd;
            skip;
        }

        // ---- ES module: export ...
        when (x.kind == 'N' and x.val == "export" and !afterDot) {
            size_t t = i + 1;
            noUse[i] = yes;
            when (jsIs(tk, t, "default")) {
                noUse[t] = yes;
                size_t d = t + 1;
                when (jsIs(tk, d, "async")) d++;
                when (jsIs(tk, d, "function") or jsIs(tk, d, "class")) {
                    size_t nm = d + 1;
                    when (jsIs(tk, nm, "*")) nm++;
                    text local = (nm < n and tk[nm].kind == 'N' and !jsIs(tk, nm, "extends")) ? tk[nm].val : text();
                    f.exports.push_back(JsExport{"default", local, x.line, no});
                    i = t;                      // the declaration itself is parsed on the next steps
                    skip;
                }
                text local = (d < n and tk[d].kind == 'N' and !kJsKeywords.count(tk[d].val) and (d + 1 >= n or jsIs(tk, d + 1, ";") or tk[d + 1].line > tk[d].line)) ? tk[d].val : text();
                f.exports.push_back(JsExport{"default", local, x.line, no});
                when (!local.empty()) noUse[d] = yes;
                i = t;
                skip;
            }
            when (jsIs(tk, t, "{") and match[t] > 0) {          // export { a, b as c } [from '...']
                listof<text> imported, local;
                parseNameList(t, match[t], imported, local);
                size_t after = match[t] + 1;
                truth fromOther = jsIs(tk, after, "from") and after + 1 < n and tk[after + 1].kind == 'S';
                for (size_t k = t; k <= (size_t)match[t]; k++) noUse[k] = yes;
                for (size_t k = 0; k < imported.size(); k++)
                    f.exports.push_back(JsExport{local[k], fromOther ? text() : imported[k], x.line, fromOther});
                when (fromOther) { addImport(tk[after + 1].val, imported, {}, x.line, yes, no); i = after + 1; }
                otherwise i = match[t];
                skip;
            }
            when (jsIs(tk, t, "*")) {                          // export * from '...'   /   export * as ns from '...'
                size_t k = t + 1;
                text asName = "*";
                when (jsIs(tk, k, "as") and k + 1 < n) { asName = tk[k + 1].val; k += 2; }
                when (jsIs(tk, k, "from") and k + 1 < n and tk[k + 1].kind == 'S') {
                    addImport(tk[k + 1].val, {"*"}, {}, x.line, yes, no);
                    f.exports.push_back(JsExport{asName, "", x.line, yes});
                    i = k + 1;
                }
                skip;
            }
            // export function / class / const ...  : the declaration is parsed below, remember that it is exported
            skip;
        }
        truth exportedHere = no;
        when (i > 0 and jsIs(tk, i - 1, "export")) exportedHere = yes;
        when (i > 1 and jsIs(tk, i - 1, "default") and jsIs(tk, i - 2, "export")) exportedHere = no;
        when (i > 1 and jsIs(tk, i - 1, "async") and jsIs(tk, i - 2, "export")) exportedHere = yes;

        // ---- CommonJS:  require('x')  /  dynamic import('x')
        when (x.kind == 'N' and (x.val == "require" or (x.val == "import" and !afterDot)) and jsIs(tk, i + 1, "(") and i + 2 < n and tk[i + 2].kind == 'S' and jsIs(tk, i + 3, ")")) {
            truth dyn = (x.val == "import");
            const text& spec = tk[i + 2].val;
            // find what the result is assigned to:  const X = require()  /  const { a, b } = require()
            listof<text> names, bound;
            size_t afterCall = i + 4;
            when (!dyn and i >= 2 and jsIs(tk, i - 1, "=")) {
                when (tk[i - 2].kind == 'N' and i >= 3 and (jsIs(tk, i - 3, "const") or jsIs(tk, i - 3, "let") or jsIs(tk, i - 3, "var"))) {
                    noUse[i - 2] = yes;
                    when (jsIs(tk, afterCall, ".") and afterCall + 1 < n and tk[afterCall + 1].kind == 'N') { names.push_back(tk[afterCall + 1].val); }
                    otherwise names.push_back("*");
                    bound.push_back(tk[i - 2].val);
                } elif ((jsIs(tk, i - 2, "}") or jsIs(tk, i - 2, "]")) and match[i - 2] > 0 and match[i - 2] >= 1 and
                         (jsIs(tk, match[i - 2] - 1, "const") or jsIs(tk, match[i - 2] - 1, "let") or jsIs(tk, match[i - 2] - 1, "var"))) {
                    size_t o = match[i - 2];
                    when (tk[o].val == "{") parseNameList(o, i - 2, names, bound);
                    otherwise names.push_back("*");
                    for (size_t k = o; k < i - 1; k++) noUse[k] = yes;
                }
            }
            when (names.empty()) names.push_back("*");
            addImport(spec, names, bound, x.line, no, dyn);
            noUse[i] = yes;
            skip;
        }

        // ---- CommonJS exports:  module.exports = ...   exports.name = ...
        when (x.kind == 'N' and !afterDot and ((x.val == "module" and jsIs(tk, i + 1, ".") and jsIs(tk, i + 2, "exports")) or x.val == "exports")) {
            size_t t = x.val == "module" ? i + 3 : i + 1;
            noUse[i] = yes;
            when (jsIs(tk, t, "=") and x.val == "module") {         // module.exports = ...
                size_t v = t + 1;
                when (jsIs(tk, v, "{") and match[v] > 0) {          // object: every key is an export
                    size_t close = match[v];
                    whole d = 0;
                    truth atKey = yes;
                    for (size_t k = v + 1; k < close; k++) {
                        when (tk[k].kind == 'O') {
                            when (tk[k].val == "(" or tk[k].val == "[" or tk[k].val == "{") d++;
                            elif (tk[k].val == ")" or tk[k].val == "]" or tk[k].val == "}") d--;
                            elif (d == 0 and tk[k].val == ",") { atKey = yes; skip; }
                        }
                        when (d != 0 or !atKey) skip;
                        when (tk[k].kind == 'N' or tk[k].kind == 'S') {
                            text key = tk[k].val, local;
                            when (jsIs(tk, k + 1, ":")) {
                                when (k + 2 < close and tk[k + 2].kind == 'N' and (k + 3 >= close + 0 or jsIs(tk, k + 3, ",") or k + 3 == close)) { local = tk[k + 2].val; noUse[k + 2] = yes; }
                            } elif (jsIs(tk, k + 1, ",") or k + 1 == close) { local = key; noUse[k] = yes; }
                            f.exports.push_back(JsExport{key, local, tk[k].line, no});
                            atKey = no;
                        }
                    }
                    skip;
                }
                text local = (v < n and tk[v].kind == 'N' and !kJsKeywords.count(tk[v].val) and (v + 1 >= n or jsIs(tk, v + 1, ";") or tk[v + 1].line > tk[v].line)) ? tk[v].val : text();
                f.exports.push_back(JsExport{"default", local, x.line, no});
                when (!local.empty()) noUse[v] = yes;
                skip;
            }
            // exports.name = ...   /   module.exports.name = ...
            when (jsIs(tk, t, ".") and t + 2 < n and tk[t + 1].kind == 'N' and jsIs(tk, t + 2, "=")) {
                text nm = tk[t + 1].val;
                noUse[t + 1] = yes;
                size_t bf = 0, bt = 0, po = 0, after = 0;
                when (parseFuncValue(t + 3, bf, bt, po, after)) {
                    addFunc(nm, i, bf, bt, po, no);
                    f.exports.push_back(JsExport{nm, nm, x.line, no});
                } otherwise {
                    text local = (t + 3 < n and tk[t + 3].kind == 'N' and !kJsKeywords.count(tk[t + 3].val) and (t + 4 >= n or jsIs(tk, t + 4, ";") or tk[t + 4].line > tk[t + 3].line)) ? tk[t + 3].val : text();
                    f.exports.push_back(JsExport{nm, local, x.line, no});
                    when (!local.empty()) noUse[t + 3] = yes;
                }
                skip;
            }
            skip;
        }

        // ---- function declaration
        when (x.kind == 'N' and x.val == "function" and !afterDot and i + 1 < n) {
            size_t p = i + 1;
            when (jsIs(tk, p, "*")) p++;
            when (p < n and tk[p].kind == 'N' and jsIs(tk, p + 1, "(") and match[p + 1] > 0) {
                size_t po = p + 1, b = match[po] + 1;
                when (jsIs(tk, b, "{") and match[b] > 0) {
                    size_t declIdx = (i > 0 and jsIs(tk, i - 1, "async") and tk[i - 1].line == x.line) ? i - 1 : i;
                    noUse[p] = yes;
                    addFunc(tk[p].val, declIdx, b, match[b], po, exportedHere);
                    frames.push_back(Frame{(size_t)match[b], 'F', tk[p].val});
                    i = b;
                    skip;
                }
            }
            // anonymous function expression: its body is an ordinary block
            when (jsIs(tk, p, "(") and match[p] > 0 and jsIs(tk, match[p] + 1, "{") and match[match[p] + 1] > 0) {
                frames.push_back(Frame{(size_t)match[match[p] + 1], 'F', text()});
                i = match[p] + 1;
                skip;
            }
        }

        // ---- class declaration / expression
        when (x.kind == 'N' and x.val == "class" and !afterDot and i + 1 < n and tk[i + 1].kind == 'N' and tk[i + 1].val != "extends") {
            size_t t = i + 1;
            ClassInfo ci;
            ci.name = tk[t].val;
            noUse[t] = yes;
            size_t b = t + 1;
            when (jsIs(tk, b, "extends")) {
                text base;
                size_t k = b + 1;
                during (k < n and !jsIs(tk, k, "{")) { when (tk[k].kind == 'N' and base.empty()) base = tk[k].val; k++; }
                ci.decorators.push_back("extends:" + base);
                b = k;
            }
            when (jsIs(tk, b, "{") and match[b] > 0) {
                ci.line = x.line;
                ci.startIdx = (whole)i;
                ci.endIdx = match[b];
                ci.endLine = tk[match[b]].line;
                ci.hasDoc = jsHasDoc(lxView, x.line);
                ci.scope = scopeNow() == 'N' ? 'N' : 'T';
                f.classes.push_back(ci);
                when (exportedHere) f.exports.push_back(JsExport{ci.name, ci.name, x.line, no});
                frames.push_back(Frame{(size_t)match[b], 'C', ci.name});
                i = b;
                skip;
            }
        }

        // ---- class methods:  [static] [async] [get|set] [*] name(params) { ... }   and arrow fields
        when (!frames.empty() and frames.back().kind == 'C' and (x.kind == 'N') and !kJsControlWords.count(x.val) and x.val != "function") {
            truth isCall = jsIs(tk, i + 1, "(") and match[i + 1] > 0 and jsIs(tk, match[i + 1] + 1, "{") and match[match[i + 1] + 1] > 0;
            when (isCall) {
                size_t po = i + 1, b = match[po] + 1;
                size_t declIdx = i;
                during (declIdx > 0 and tk[declIdx - 1].kind == 'N' and tk[declIdx - 1].line == x.line and
                        (tk[declIdx - 1].val == "static" or tk[declIdx - 1].val == "async" or tk[declIdx - 1].val == "get" or tk[declIdx - 1].val == "set")) declIdx--;
                noUse[i] = yes;
                addFunc(x.val, declIdx, b, match[b], po, no);
                frames.push_back(Frame{(size_t)match[b], 'F', x.val});
                i = b;
                skip;
            }
            when (jsIs(tk, i + 1, "=") and !isCall) {
                size_t bf = 0, bt = 0, po = 0, after = 0;
                when (parseFuncValue(i + 2, bf, bt, po, after)) {
                    noUse[i] = yes;
                    addFunc(x.val, i, bf, bt, po, no);
                    when (tk[bf].kind == 'O' and tk[bf].val == "{") { frames.push_back(Frame{(size_t)bt, 'F', x.val}); i = bf; }
                    skip;
                }
            }
        }

        // ---- variable declarations:  const/let/var name = ...
        when (x.kind == 'N' and (x.val == "const" or x.val == "let" or x.val == "var") and !afterDot and i + 1 < n) {
            size_t t = i + 1;
            when (tk[t].kind == 'N' and jsIs(tk, t + 1, "=")) {
                noUse[t] = yes;
                const text nm = tk[t].val;
                size_t bf = 0, bt = 0, po = 0, after = 0;
                when (parseFuncValue(t + 2, bf, bt, po, after)) {
                    size_t id = addFunc(nm, i, bf, bt, po, exportedHere);
                    (void)id;
                    when (tk[bf].kind == 'O' and tk[bf].val == "{") { frames.push_back(Frame{(size_t)bt, 'F', nm}); i = bf; }
                    skip;
                }
                when (jsIs(tk, t + 2, "class") and t + 3 < n) {           // const A = class B { ... }  (rare)
                    when (exportedHere) f.exports.push_back(JsExport{nm, nm, x.line, no});
                    skip;
                }
                when (exportedHere) f.exports.push_back(JsExport{nm, nm, x.line, no});
                skip;
            }
            // destructuring:  const { a, b } = obj;   (the names are declarations, not uses)
            when ((jsIs(tk, t, "{") or jsIs(tk, t, "[")) and match[t] > 0) {
                size_t close = match[t];
                for (size_t k = t; k <= close; k++) when (tk[k].kind == 'N') noUse[k] = yes;
                skip;
            }
        }

        // ---- file references in calls like readFileSync('x'), fetch('./x.json'), spawn('python', ['a.py'])
        when (x.kind == 'N' and jsIs(tk, i + 1, "(") and match[i + 1] > 0 and (kJsFileCalls.count(x.val) or x.val == "join" or x.val == "resolve")) {
            size_t open = i + 1, close = match[open];
            truth isFileCall = kJsFileCalls.count(x.val) > 0;
            truth isShell = kJsShellCalls.count(x.val) > 0;
            auto inspect = [&](size_t a, size_t b) {
                PathVal pv;
                when (jsEvalPathArg(tk, match, a, b, f, pv) and pv.valid) {
                    when (isFileCall or pv.isAbsHint or looksLikeFilePath(pv.rel)) addResourceCandidate(f, pv);
                }
                when (isShell) {
                    for (size_t k = a; k < b; k++)
                        when (tk[k].kind == 'S' and contains(tk[k].val, " "))
                            for (const text& w : words(tk[k].val)) when (looksLikeFilePath(w)) addResourceCandidate(f, PathVal{yes, w, no});
                }
            };
            // path.join / resolve calls are evaluated as a whole
            when (x.val == "join" or x.val == "resolve") {
                size_t s0 = i;
                when (i >= 2 and jsIs(tk, i - 1, ".") and tk[i - 2].kind == 'N') s0 = i - 2;
                PathVal pv;
                when (jsEvalPathArg(tk, match, s0, close + 1, f, pv) and pv.valid and looksLikeFilePath(pv.rel)) addResourceCandidate(f, pv);
                skip;
            }
            for (auto arg : splitTopArgs(tk, open + 1, close)) {
                size_t a = arg.first, b = arg.second;
                when (b - a >= 2 and jsIs(tk, a, "[") and match[a] == (whole)b - 1) {
                    for (auto elem : splitTopArgs(tk, a + 1, b - 1)) inspect(elem.first, elem.second);
                } otherwise inspect(a, b);
            }
        }
    }

    // count every use of a name
    for (size_t i = 0; i < n; i++) {
        when (tk[i].kind != 'N' or noUse[i] or kJsKeywords.count(tk[i].val)) skip;
        f.useCount[tk[i].val]++;
    }
}
