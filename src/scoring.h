// scoring.h - PHASE 5b: SCORING AND IMPACT
//  * every strength / weakness gets a category, points, a plain "why" and the code line as evidence
//  * every file and the whole project get scores out of 100 (5 categories + overall)
//  * "impact": what the scores and the code size would look like after the suggested changes
// All numbers come from the real scan. Nothing is invented.
#pragma once
#include "common.h"
#include "analysis.h"

static const listof<text> kCategories = {"cleanliness", "maintainability", "complexity", "safety", "structure"};
static const whole kRuleCap = 15;          // one rule can take at most 15 points from one file

struct RuleDef {
    const char* id;
    const char* category;
    whole low, med, high;                  // points lost per finding, by severity (strengths: points gained = low)
    const char* title;
    const char* why;
};

static const RuleDef kRules[] = {
    {"long-function",       "maintainability", 0, 5, 8, "Long function", "Long functions are hard to read, test and change, and bugs hide in them."},
    {"deep-nesting",        "complexity",      0, 4, 7, "Deep nesting", "Many nested blocks make the logic hard to follow and easy to break."},
    {"high-complexity",     "complexity",      0, 5, 8, "High complexity", "Many branches mean many paths to test, and every path can hide a bug."},
    {"many-parameters",     "maintainability", 2, 2, 2, "Many parameters", "Long parameter lists are easy to call in the wrong order and hard to extend."},
    {"large-file",          "maintainability", 3, 5, 5, "Large file", "A big file holds many responsibilities, so changes in one place can break another."},
    {"high-fan-out",        "structure",       3, 5, 5, "Tight coupling", "A file that depends on many others breaks whenever any of them changes."},
    {"hub-file",            "structure",       0, 0, 0, "Hub file", "Many files depend on it, so a mistake here spreads everywhere. Not penalised, but keep it stable."},
    {"circular-dependency", "structure",       0, 0, 10, "Circular dependency", "Files that import each other cannot be understood, tested or reused alone, and can fail at start-up."},
    {"missing-docs",        "maintainability", 2, 2, 2, "Missing documentation", "Without short comments, new readers must study the code to learn what it does."},
    {"star-import",         "cleanliness",     2, 2, 2, "Star import", "It hides where each name comes from and can silently overwrite other names."},
    {"bare-except",         "safety",          0, 5, 5, "Bare except", "It catches every error, including ones you did not expect, and hides real bugs."},
    {"empty-catch",         "safety",          0, 5, 5, "Empty catch block", "Errors disappear silently, so failures are very hard to find later."},
    {"dead-file",           "structure",       0, 4, 4, "Unused file", "A file nobody uses adds noise and may confuse readers into thinking it matters."},
    {"dead-code",           "cleanliness",     1, 1, 1, "Dead code", "Code that never runs still has to be read and maintained, and can mislead readers."},
    {"no-var",              "cleanliness",     2, 2, 2, "Use of var", "var has confusing scope rules and allows accidental redeclaration."},
    {"loose-equality",      "cleanliness",     2, 2, 2, "Loose equality", "== and != convert types silently, so 0 == '' is true, which causes subtle bugs."},
    {"console-log",         "cleanliness",     1, 1, 1, "Leftover debug output", "Debug prints slow output, leak information and clutter the console."},
    {"debugger",            "cleanliness",     2, 2, 2, "Debugger statement", "It pauses execution for anyone who opens the developer tools."},
    {"eval-use",            "safety",          0, 0, 10, "eval / new Function", "Running text as code lets attackers run their own code and blocks optimisation."},
    {"inner-html",          "safety",          0, 4, 4, "innerHTML assignment", "Inserting raw HTML can allow cross-site scripting (XSS) attacks."},
    {"document-write",      "safety",          2, 2, 2, "document.write", "It blocks page loading and can overwrite the whole page."},
    // strengths: the points are a small credit
    {"small-functions",     "maintainability", 3, 3, 3, "Small functions", "Short functions are easy to read, test and reuse."},
    {"well-documented",     "maintainability", 3, 3, 3, "Well documented", "Documented code is faster for new readers to understand."},
    {"low-coupling",        "structure",       2, 2, 2, "Low coupling", "Few dependencies mean the file can change without breaking others."},
    {"shallow-nesting",     "complexity",      2, 2, 2, "Shallow nesting", "Flat code is easier to follow."},
    {"simple-logic",        "complexity",      2, 2, 2, "Simple logic", "Few branches mean few paths to test."},
    {"no-dead-code",        "cleanliness",     2, 2, 2, "No dead code", "Everything in the file is used."},
    {"no-cycles",           "structure",       0, 0, 0, "No circular dependencies", "Every file can be understood without looping back."},
};

func findRule(const text& id) -> const RuleDef* {
    for (const RuleDef& r : kRules) when (id == r.id) give &r;
    give nullptr;
}

func catIndex(const text& c) -> whole {
    for (size_t i = 0; i < kCategories.size(); i++) when (kCategories[i] == c) give (whole)i;
    give 0;
}

func langName(char l) -> text { give l == 'J' ? "JavaScript" : "Python"; }

// fills category, points, why, evidence and language of every finding
func assignScoring(Project& P) -> nothing {
    unordered_map<text, whole> byPath;
    for (size_t i = 0; i < P.files.size(); i++) byPath[P.files[i].path] = (whole)i;
    for (Finding& fd : P.findings) {
        const RuleDef* r = findRule(fd.rule);
        fd.category = r ? r->category : "cleanliness";
        fd.why = r ? r->why : "";
        when (fd.kind == "strength") fd.points = r ? r->low : 0;
        elif (fd.kind == "risk") fd.points = 0;
        else {
            whole base = !r ? 1 : (fd.severity == "HIGH" ? r->high : (fd.severity == "MEDIUM" ? r->med : r->low));
            when (fd.rule == "dead-code") base = min(8, fd.amount);
            elif (fd.rule == "console-log" or fd.rule == "no-var" or fd.rule == "loose-equality") base = min(6, base + fd.amount / 4);
            fd.points = base;
        }
        auto it = byPath.find(fd.file);
        when (it == byPath.end()) { fd.lang = "(project)"; skip; }
        const FileInfo& f = P.files[it->second];
        fd.lang = langName(f.lang);
        when (fd.line >= 1 and (size_t)fd.line <= f.src.size() and fd.kind != "strength" and fd.rule != "dead-file" and fd.rule != "dead-code")
            fd.evidence = clip(strip(f.src[fd.line - 1]), 160);
    }
    // dead-code findings: show the first dead item as evidence
    for (Finding& fd : P.findings) when (fd.rule == "dead-code") {
        for (const DeadItem& d : P.dead)
            when (d.file == fd.file and d.kind != "file") {
                const FileInfo* ff = nullptr;
                for (const FileInfo& f : P.files) when (f.path == d.file) { ff = &f; break; }
                when (ff and d.line >= 1 and (size_t)d.line <= ff->src.size()) { fd.evidence = clip(strip(ff->src[d.line - 1]), 160); fd.line = d.line; }
                stop;
            }
    }
}

// ---------------------------------------------------------------- score calculation
struct ScoreSet {
    listof<whole> file;                  // overall score per file
    listof<listof<whole>> cat;           // per file, per category
    listof<whole> proj;                  // project score per category
    whole overall = 100;
    whole files = 0;                     // number of files counted
};

func clamp100(double v) -> whole { give (whole)max(0.0, min(100.0, v + 0.5)); }

// keepFinding[i]: is finding i still present?   keepFile[i]: is file i still present?
func scoreProject(const Project& P, const listof<char>& keepFinding, const listof<char>& keepFile, const listof<double>* weights = nullptr) -> ScoreSet {
    size_t n = P.files.size();
    ScoreSet S;
    unordered_map<text, whole> byPath;
    for (size_t i = 0; i < n; i++) byPath[P.files[i].path] = (whole)i;
    listof<listof<double>> ded(n, listof<double>(5, 0)), cred(n, listof<double>(5, 0));
    listof<unordered_map<text, whole>> used(n);
    listof<double> projDed(5, 0);
    for (size_t k = 0; k < P.findings.size(); k++) {
        when (!keepFinding[k]) skip;
        const Finding& fd = P.findings[k];
        whole c = catIndex(fd.category);
        auto it = byPath.find(fd.file);
        when (it == byPath.end()) { when (fd.kind == "weakness") projDed[c] += fd.points; skip; }
        whole i = it->second;
        when (!keepFile[i]) skip;
        when (fd.kind == "strength") cred[i][c] += fd.points;
        elif (fd.kind == "weakness") {
            whole room = kRuleCap - used[i][fd.rule];
            whole taken = max(0, min(fd.points, room));
            used[i][fd.rule] += taken;
            ded[i][c] += taken;
        }
    }
    S.file.assign(n, 100);
    S.cat.assign(n, listof<whole>(5, 100));
    listof<double> sum(5, 0);
    double weight = 0;
    for (size_t i = 0; i < n; i++) {
        when (!keepFile[i]) skip;
        double total = 0;
        for (size_t c = 0; c < 5; c++) {
            S.cat[i][c] = clamp100(100 - ded[i][c] + cred[i][c]);
            total += S.cat[i][c];
        }
        S.file[i] = clamp100(total / 5);
        double w = weights ? max(1.0, (*weights)[i]) : max(1, P.files[i].codeLines);
        for (size_t c = 0; c < 5; c++) sum[c] += S.cat[i][c] * w;
        weight += w;
        S.files++;
    }
    S.proj.assign(5, 100);
    double all = 0;
    for (size_t c = 0; c < 5; c++) {
        double v = weight > 0 ? sum[c] / weight : 100;
        S.proj[c] = clamp100(v - projDed[c]);
        all += S.proj[c];
    }
    S.overall = clamp100(all / 5);
    give S;
}

// ---------------------------------------------------------------- impact of the suggested changes
struct ImpactRow { text label, unit; double now = 0, safe = 0, best = 0; };
struct ImpactNote { text area, message; };
struct Impact {
    listof<ImpactRow> rows;
    listof<ImpactNote> notes;
    whole linesNow = 0, linesRemoved = 0;
    whole dead = 0, deadFiles = 0, unreachable = 0, unusedImports = 0;
};

func buildImpact(const Project& P) -> Impact {
    size_t n = P.files.size();
    Impact I;
    listof<char> allF(P.findings.size(), 1), allFile(n, 1);
    ScoreSet now = scoreProject(P, allF, allFile);

    // ---- which lines and files a dead-code clean-up removes (counted once)
    unordered_map<text, whole> byPath;
    for (size_t i = 0; i < n; i++) byPath[P.files[i].path] = (whole)i;
    listof<char> fileGone(n, 0);
    for (const DeadItem& d : P.dead) when (d.kind == "file") fileGone[byPath[d.file]] = 1;
    listof<listof<char>> gone(n);
    for (size_t i = 0; i < n; i++) gone[i].assign(P.files[i].lex.totalLines + 2, 0);
    for (const DeadItem& d : P.dead) {
        whole i = byPath[d.file];
        when (d.kind == "file") skip;
        for (whole ln = max(1, d.line); ln <= d.endLine and ln < (whole)gone[i].size(); ln++) gone[i][ln] = 1;
    }
    whole removed = 0, total = 0;
    for (size_t i = 0; i < n; i++) {
        total += P.files[i].lex.totalLines;
        when (fileGone[i]) { removed += P.files[i].lex.totalLines; skip; }
        for (char g : gone[i]) removed += g;
    }
    I.linesNow = total;
    I.linesRemoved = removed;

    // ---- findings that disappear after the clean-up
    listof<char> keepSafe(P.findings.size(), 1);
    for (size_t k = 0; k < P.findings.size(); k++) {
        const Finding& fd = P.findings[k];
        when (fd.rule == "dead-code" or fd.rule == "dead-file") { keepSafe[k] = 0; skip; }
        auto it = byPath.find(fd.file);
        when (it == byPath.end()) skip;
        whole i = it->second;
        when (fileGone[i]) { keepSafe[k] = 0; skip; }
        when (fd.kind == "weakness" and fd.line >= 1 and (size_t)fd.line < gone[i].size() and gone[i][fd.line]) keepSafe[k] = 0;
    }
    listof<char> fileSafe(n, 1);
    // after the clean-up a file is smaller, so it weighs less in the project average
    listof<double> weightAfter(n, 1);
    for (size_t i = 0; i < n; i++) {
        when (fileGone[i]) { fileSafe[i] = 0; skip; }
        whole goneLines = 0;
        for (char g : gone[i]) goneLines += g;
        double keepShare = P.files[i].lex.totalLines > 0 ? 1.0 - (double)goneLines / P.files[i].lex.totalLines : 1.0;
        weightAfter[i] = max(1, P.files[i].codeLines) * max(0.0, keepShare);
    }
    ScoreSet safe = scoreProject(P, keepSafe, fileSafe, &weightAfter);

    // ---- best case: every weakness fixed (an upper limit, not a promise)
    listof<char> keepBest(P.findings.size(), 1);
    for (size_t k = 0; k < P.findings.size(); k++) when (P.findings[k].kind == "weakness") keepBest[k] = 0;
    ScoreSet best = scoreProject(P, keepBest, fileSafe, &weightAfter);

    auto countWeak = [&](const listof<char>& keep, const text& sev) {
        whole c = 0;
        for (size_t k = 0; k < P.findings.size(); k++)
            when (keep[k] and P.findings[k].kind == "weakness" and P.findings[k].severity == sev) c++;
        give c;
    };
    for (const DeadItem& d : P.dead) {
        I.dead++;
        when (d.kind == "file") I.deadFiles++;
        elif (d.kind == "unreachable") I.unreachable++;
        elif (d.kind == "import") I.unusedImports++;
    }
    whole deadAfterSafe = 0;
    auto row = [&](const text& label, const text& unit, double a, double b, double c) {
        ImpactRow r; r.label = label; r.unit = unit; r.now = a; r.safe = b; r.best = c;
        I.rows.push_back(r);
    };
    row("Overall score", "/100", now.overall, safe.overall, best.overall);
    for (size_t c = 0; c < 5; c++) row("Score: " + kCategories[c], "/100", now.proj[c], safe.proj[c], best.proj[c]);
    row("Lines of code", "lines", total, total - removed, total - removed);
    row("Dead code items", "items", I.dead, deadAfterSafe, 0);
    row("Unused files", "files", I.deadFiles, 0, 0);
    row("Unreachable code blocks", "blocks", I.unreachable, 0, 0);
    row("Unused imports", "imports", I.unusedImports, 0, 0);
    row("High-severity weaknesses", "items", countWeak(allF, "HIGH"), countWeak(keepSafe, "HIGH"), 0);
    row("Medium-severity weaknesses", "items", countWeak(allF, "MEDIUM"), countWeak(keepSafe, "MEDIUM"), 0);
    row("Low-severity weaknesses", "items", countWeak(allF, "LOW"), countWeak(keepSafe, "LOW"), 0);

    // ---- what the change means, in every sense (numbers from this scan only)
    auto pct = [&](whole a, whole b) -> text { give b > 0 ? to_string((whole)(100.0 * a / b + 0.5)) + "%" : text("0%"); };
    whole byCat[5] = {0, 0, 0, 0, 0};
    for (const Finding& fd : P.findings) when (fd.kind == "weakness") byCat[catIndex(fd.category)]++;
    I.notes.push_back({"Cleaner code", "A dead-code clean-up removes about " + to_string(removed) + " of " + to_string(total) + " lines (" + pct(removed, total) +
        "): " + to_string(I.dead) + " unused item(s), including " + to_string(I.deadFiles) + " unused file(s)."});
    I.notes.push_back({"Readability", to_string(I.unusedImports) + " unused import(s) and " + to_string(I.unreachable) +
        " unreachable block(s) would no longer distract the reader."});
    I.notes.push_back({"Maintainability", to_string(byCat[1]) + " maintainability weakness(es) (long functions, large files, many parameters, missing docs). Fixing them would lift the maintainability score from " +
        to_string(now.proj[1]) + " to " + to_string(best.proj[1]) + " (best case)."});
    I.notes.push_back({"Complexity", to_string(byCat[2]) + " complexity weakness(es) (deep nesting, many branches). Splitting those functions would move the complexity score from " +
        to_string(now.proj[2]) + " to " + to_string(best.proj[2]) + " (best case)."});
    I.notes.push_back({"Safety", to_string(byCat[3]) + " risky pattern(s) found (bare/empty error handling, eval, innerHTML). Each one is a place where a bug or attack could pass unnoticed."});
    I.notes.push_back({"Structure", to_string(byCat[4]) + " structure issue(s) (circular dependencies, tight coupling, unused files). The structure score would move from " +
        to_string(now.proj[4]) + " to " + to_string(best.proj[4]) + " (best case)."});
    I.notes.push_back({"Performance", "The analyzer never runs the code, so it cannot measure speed and makes no speed claim. Removing dead code mostly helps people, not the CPU. "
        "The only direct effect: each unused import (" + to_string(I.unusedImports) + " here) is still loaded when the file starts, so removing them can shorten start-up slightly."});
    give I;
}
