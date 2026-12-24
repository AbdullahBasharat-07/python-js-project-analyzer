// ============================================================
//  analyzer.cpp - Code Project Analyzer (main program): Python + JavaScript
//  Written in MixLang (mylang.h).
//
//  Usage:  analyzer <project folder or GitHub link> [output folder]
//
//  Pipeline:  read files -> lexer -> parser (per language) -> symbol table / dependency graph
//             -> dead code + strength/weakness rules -> scoring + impact -> report.json + report.html
// ============================================================
#include "common.h"
#include "lexer.h"
#include "parser.h"
#include "lexer_js.h"
#include "parser_js.h"
#include "analysis.h"
#include "analysis_js.h"
#include "scoring.h"
#include "pipeline.h"
#include "report.h"

// folders that never contain the project's own code
static const unordered_set<text> kSkipDirs = {
    ".git", "venv", ".venv", "env", "node_modules", "__pycache__", "site-packages", "build", "dist"
};

func isGitLink(const text& s) -> truth {
    give startswith(s, "http://") or startswith(s, "https://") or startswith(s, "git@");
}

// the link is handed to the "git" command, so only plain URL characters are allowed
func isSafeLink(const text& s) -> truth {
    static const text allowed = "-._~:/@%+=";
    for (letter c : s) when (!isalnum((unsigned char)c) and allowed.find(c) == text::npos) give no;
    give yes;
}

// "https://github.com/user/repo.git/" -> "repo"
func repoName(text url) -> text {
    during (!url.empty() and url.back() == '/') url.pop_back();
    when (endswith(url, ".git")) url.erase(url.size() - 4);
    size_t cut = url.find_last_of("/:");
    give cut == text::npos ? url : url.substr(cut + 1);
}

// collects .py files, JavaScript files and all other files recursively at any depth as sorted "/" relative paths
func collectFiles(const fs::path& root, listof<text>& pyOut, listof<text>& jsOut, listof<text>& otherOut) -> nothing {
    error_code iterEc, entryEc;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, iterEc), done;
         !iterEc and it != done; it.increment(iterEc)) {
        entryEc.clear();
        text name = it->path().filename().string();
        when (it->is_directory(entryEc)) {
            when (kSkipDirs.count(name) or startswith(name, ".") or endswith(name, ".egg-info"))
                it.disable_recursion_pending();
            skip;
        }
        when (entryEc or !it->is_regular_file(entryEc)) skip;
        text rel = fs::relative(it->path(), root, entryEc).generic_string();
        when (entryEc or rel.empty()) skip;
        text ext = lower(it->path().extension().string());
        when (ext == ".py") pyOut.push_back(rel);
        elif (isJsPath(rel) and !contains(lower(name), ".min.")) jsOut.push_back(rel);       // minified files are not analysed
        elif (ext != ".pyc" and ext != ".pyo") otherOut.push_back(rel);
    }
    sort(pyOut.begin(), pyOut.end());
    sort(jsOut.begin(), jsOut.end());
    sort(otherOut.begin(), otherOut.end());
}

func readFile(const fs::path& p, text& content) -> truth {
    ifstream in(p, ios::binary);
    when (!in) give no;
    ostringstream buf;
    buf << in.rdbuf();
    content = buf.str();
    give yes;
}

func writeFile(const fs::path& p, const text& content) -> nothing {
    ofstream out(p, ios::binary);
    out << content;
}

// package.json names the program's entry files ("main", "module", "bin", and "node file.js" in scripts)
func findEntryHints(const fs::path& root, const listof<text>& otherPaths, Project& P) -> nothing {
    for (const text& rel : otherPaths) {
        when (baseName(rel) != "package.json") skip;
        text json;
        when (!readFile(root / rel, json)) skip;
        text dir = dirOf(rel);
        size_t pos = 0;
        // every quoted value that ends in .js / .mjs / .cjs after one of the key words
        for (const text& key : listof<text>{"\"main\"", "\"module\"", "\"bin\"", "\"scripts\"", "\"exports\""}) {
            pos = json.find(key);
            when (pos == text::npos) skip;
            size_t endAt = key == "\"scripts\"" or key == "\"exports\"" or key == "\"bin\"" ? json.find('}', pos) : json.find(',', pos);
            when (endAt == text::npos) endAt = json.size();
            text part = json.substr(pos, endAt - pos);
            for (const text& w : words(replace_all(replace_all(part, "\"", " "), ":", " "))) {
                text v = w;
                when (!isJsPath(v)) skip;
                truth esc = no;
                text norm = normalizePosixPath(dir.empty() ? v : dir + "/" + v, esc);
                when (!esc) P.entryHints.push_back(norm);
            }
        }
    }
}

// splits the source into lines (kept as evidence for the report)
func splitLines(const text& content) -> listof<text> {
    listof<text> out = split(content, "\n");
    for (text& l : out) when (!l.empty() and l.back() == '\r') l.pop_back();
    give out;
}

start_args {
    auto began = chrono::steady_clock::now();
    text target = argc >= 2 ? text(argv[1]) : ask("Project folder or GitHub link: ");
    text outDir = argc >= 3 ? text(argv[2]) : ".";
    target = strip(target);
    when (target.size() >= 2 and target.front() == '"' and target.back() == '"') target = target.substr(1, target.size() - 2);

    error_code ec;
    fs::create_directories(outDir, ec);

    // 1. get the project: a GitHub link is downloaded with git, a folder is used as it is
    fs::path root = target;
    when (isGitLink(target)) {
        when (!isSafeLink(target)) { cerr << "This link contains characters that are not allowed." << newline; give 1; }
        root = fs::path(outDir) / "repos" / repoName(target);
        when (!fs::exists(root)) {
            say "Downloading " << target << " ..." << endl;
            text cmd = "git clone --depth 1 \"" + target + "\" \"" + root.string() + "\"";
            when (system(cmd.c_str()) != 0) { cerr << "Could not download the project. Is Git installed and the link correct?" << newline; give 3; }
        }
    }
    when (!fs::is_directory(root, ec)) { cerr << "Folder not found: " << target << newline; give 1; }

    Project P;
    fs::path absRoot = fs::weakly_canonical(root, ec);
    P.root = absRoot.generic_string();
    P.name = absRoot.filename().string();
    when (P.name.empty()) P.name = absRoot.parent_path().filename().string();

    // 2. read every file, then lexer + parser (Python and JavaScript each have their own)
    listof<text> paths, jsPaths;
    collectFiles(root, paths, jsPaths, P.projectOtherPaths);
    when (paths.empty() and jsPaths.empty()) { cerr << "No Python or JavaScript files found in " << target << newline; give 2; }
    foreach(rel, paths) {
        text content;
        when (!readFile(root / rel, content) or content.size() > 2000000) { P.skippedFiles++; skip; }
        FileInfo f;
        f.path = rel;
        f.src = splitLines(content);
        f.lex = lexPython(content);
        parseFile(f);
        P.files.push_back(f);
    }
    foreach(rel, jsPaths) {
        text content;
        when (!readFile(root / rel, content) or content.size() > 2000000) { P.skippedFiles++; skip; }
        FileInfo f;
        f.path = rel;
        f.lang = 'J';
        f.src = splitLines(content);
        JsLex lx = lexJs(content);
        f.jtoks = lx.toks;
        f.docLines = lx.docEndLines;
        f.lex.totalLines = lx.totalLines;
        f.codeLines = lx.codeLines;
        parseJsFile(f);
        P.files.push_back(f);
    }
    findEntryHints(root, P.projectOtherPaths, P);

    // 3. symbol table, dependency graph, dead code, strengths and weaknesses
    runAnalysis(P);

    // 4. reports
    text made = nowString();
    writeFile(fs::path(outDir) / "report.json", writeJson(P, made));
    writeFile(fs::path(outDir) / "report.html", writeHtml(P, made));

    // 5. short summary in the terminal
    Summary s = summarize(P);
    double secs = chrono::duration<double>(chrono::steady_clock::now() - began).count();
    print("\nProject:", P.name);
    print("Files:", s.files, "(Python", s.pyFiles, ", JavaScript", s.jsFiles, ") Lines:", s.lines, " Dependencies:", s.edges, " Circular groups:", s.cycles);
    print("Overall score:", s.score, "/ 100");
    print("Dead code items:", s.dead, " Weaknesses:", s.weak, " Strengths:", s.strong);
    when (!P.resources.empty()) print("Used files of other languages:", len(P.resources));
    when (P.skippedFiles > 0) print("Skipped", P.skippedFiles, "unreadable or very large file(s)");
    say newline << "File\tDepends on\tUsed by" << newline;
    listof<whole> order(P.files.size());
    iota(order.begin(), order.end(), 0);
    stable_sort(order.begin(), order.end(), [&](whole a, whole b) { give P.usedBy[a].size() > P.usedBy[b].size(); });
    for (size_t k = 0; k < order.size() and k < 10; k++)
        say P.files[order[k]].path << "\t" << P.dependsOn[order[k]].size() << "\t" << P.usedBy[order[k]].size() << newline;
    print("\nAnalysed in", secs, "seconds. Report:", (fs::path(outDir) / "report.html").string());
    give 0;
}
