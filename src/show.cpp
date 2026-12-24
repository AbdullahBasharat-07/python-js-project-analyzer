// show.cpp - demo tool: prints the lexer tokens, symbol table, dependencies and dead code of a project
// as tables in the terminal (Python and JavaScript).
// usage: show <project folder> [file to show tokens for, e.g. main.py or src/index.js]
#include "common.h"
#include "lexer.h"
#include "parser.h"
#include "lexer_js.h"
#include "parser_js.h"
#include "analysis.h"
#include "analysis_js.h"
#include "scoring.h"
#include "pipeline.h"

start_args {
    when (argc < 2) { print("usage: show <folder> [file]"); give 1; }
    fs::path root = argv[1];
    text pick = argc >= 3 ? text(argv[2]) : "";
    Project P;
    P.root = root.generic_string();
    for (auto& e : fs::recursive_directory_iterator(root)) {
        when (!e.is_regular_file()) skip;
        text rel = fs::relative(e.path(), root).generic_string();
        when (contains(rel, "node_modules/") or contains(rel, "venv/") or contains(rel, ".git/") or contains(rel, "__pycache__/")) skip;
        ifstream in(e.path(), ios::binary);
        ostringstream buf;
        buf << in.rdbuf();
        FileInfo f;
        f.path = rel;
        f.src = split(buf.str(), "\n");
        when (endswith(rel, ".py")) { f.lex = lexPython(buf.str()); parseFile(f); }
        elif (isJsPath(rel)) {
            JsLex lx = lexJs(buf.str());
            f.lang = 'J'; f.jtoks = lx.toks; f.docLines = lx.docEndLines;
            f.lex.totalLines = lx.totalLines; f.codeLines = lx.codeLines;
            parseJsFile(f);
        } otherwise { P.projectOtherPaths.push_back(rel); skip; }
        P.files.push_back(f);
    }
    runAnalysis(P);

    // one table row: every column padded to a fixed width, long text is cut
    auto row = [](const listof<text>& cells, const listof<whole>& w) {
        for (size_t i = 0; i < cells.size(); i++) {
            text c = cells[i];
            when ((whole)c.size() > w[i]) c = c.substr(0, w[i] - 3) + "...";
            say "| " << c << text(w[i] - c.size() + 1, ' ');
        }
        say "|" << newline;
    };
    auto rule = [](const listof<whole>& w) {
        foreach(n, w) say "+" << text(n + 2, '-');
        say "+" << newline;
    };
    auto head = [&](const text& title, const listof<text>& names, const listof<whole>& w) {
        print("\n" + title);
        rule(w); row(names, w); rule(w);
    };
    auto num = [](whole n) { give std::to_string(n); };

    listof<whole> w1 = {5, 40, 10};
    head("1. TOKENS (lexeme -> token type) of " + (pick.empty() ? text("(pass a file name to see its tokens)") : pick), {"Line", "Lexeme", "Token"}, w1);
    foreach(f, P.files) {
        when (f.path != pick) skip;
        auto nameOf = [](letter k) -> text { give k == 'N' ? "NAME" : k == 'D' ? "NUMBER" : k == 'S' ? "STRING" : k == 'R' ? "REGEX" : "OPERATOR"; };
        when (f.lang == 'J') { foreach(t, f.jtoks) row({num(t.line), t.val, nameOf(t.kind)}, w1); }
        otherwise { foreach(ln, f.lex.lines) foreach(t, ln.toks) row({num(t.line), t.val, nameOf(t.kind)}, w1); }
    }
    rule(w1);

    listof<whole> w2 = {28, 10, 9, 28, 5};
    head("2. SYMBOL TABLE (functions, classes and imports found by the parser)", {"File", "Language", "Type", "Name", "Line"}, w2);
    foreach(f, P.files) {
        text lang = langName(f.lang);
        foreach(c, f.classes) row({f.path, lang, "class", c.name, num(c.line)}, w2);
        foreach(fn, f.funcs) row({f.path, lang, fn.scope == 'M' ? "method" : "function", fn.name, num(fn.line)}, w2);
        foreach(im, f.imports) row({f.path, lang, "import", f.lang == 'J' ? im.spec : im.module, num(im.line)}, w2);
    }
    rule(w2);

    listof<whole> w3 = {34, 34};
    head("3. DEPENDENCIES (file -> file it uses)", {"File", "Depends on"}, w3);
    for (size_t i = 0; i < P.files.size(); i++)
        for (whole j : P.dependsOn[i]) row({P.files[i].path, P.files[j].path}, w3);
    foreach(r, P.resources) for (whole u : r.usedBy) row({P.files[u].path, r.path + "  (other language)"}, w3);
    rule(w3);

    listof<whole> w4 = {28, 5, 11, 26, 44};
    head("4. DEAD CODE", {"File", "Line", "Type", "Name", "Reason"}, w4);
    foreach(d, P.dead) row({d.file, num(d.line), d.kind, d.name, d.reason}, w4);
    rule(w4);

    listof<whole> w5 = {28, 9, 8, 6, 44};
    head("5. WEAKNESSES (rule, points lost, reason)", {"File", "Line", "Severity", "Points", "Rule: why it matters"}, w5);
    foreach(f, P.findings) when (f.kind == "weakness") row({f.file, num(f.line), f.severity, "-" + num(f.points), f.rule + ": " + f.why}, w5);
    rule(w5);
    give 0;
}
