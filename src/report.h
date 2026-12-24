// report.h - PHASE 6: OUTPUT
// Turns the analysis result into report.json (read by the VS Code extension) and report.html
// (one self-contained dashboard page: it works offline and holds the same data as the JSON).
#pragma once
#include "common.h"
#include "analysis.h"
#include "scoring.h"
#include "report_page.h"

struct Summary { whole files = 0, pyFiles = 0, jsFiles = 0, lines = 0, funcs = 0, classes = 0, edges = 0, cycles = 0, dead = 0, weak = 0, strong = 0, score = 100; };

func summarize(const Project& P) -> Summary {
    Summary s;
    s.files = (whole)P.files.size();
    for (const FileInfo& f : P.files) {
        s.lines += f.lex.totalLines; s.funcs += len(f.funcs); s.classes += len(f.classes);
        when (f.lang == 'J') s.jsFiles++; otherwise s.pyFiles++;
    }
    for (const auto& d : P.dependsOn) s.edges += len(d);
    s.cycles = len(P.cycles);
    s.dead = len(P.dead);
    for (const Finding& f : P.findings) {
        when (f.kind == "weakness") s.weak++;
        elif (f.kind == "strength") s.strong++;
    }
    listof<char> allF(P.findings.size(), 1), allFile(P.files.size(), 1);
    s.score = scoreProject(P, allF, allFile).overall;
    give s;
}

// ---------------------------------------------------------------- JSON (also embedded in report.html)
func writeJson(const Project& P, const text& when_made) -> text {
    Summary s = summarize(P);
    listof<char> allF(P.findings.size(), 1), allFile(P.files.size(), 1);
    ScoreSet S = scoreProject(P, allF, allFile);
    Impact I = buildImpact(P);
    ostringstream o;
    auto q = [](const text& v) { return "\"" + jsonEscape(v) + "\""; };
    auto b = [](truth v) { return v ? "true" : "false"; };
    auto paths = [&](const set<whole>& ids) {
        text out = "[";
        for (whole j : ids) out += (out.size() > 1 ? "," : "") + q(P.files[j].path);
        give out + "]";
    };
    unordered_set<text> deadFiles;
    for (const DeadItem& d : P.dead) when (d.kind == "file") deadFiles.insert(d.file);

    // lines per language
    whole pyLines = 0, jsLines = 0;
    for (const FileInfo& f : P.files) { when (f.lang == 'J') jsLines += f.lex.totalLines; otherwise pyLines += f.lex.totalLines; }

    o << "{\"project\":" << q(P.name) << ",\"root\":" << q(P.root) << ",\"generated\":" << q(when_made)
      << ",\"summary\":{\"files\":" << s.files << ",\"lines\":" << s.lines << ",\"functions\":" << s.funcs
      << ",\"classes\":" << s.classes << ",\"dependencies\":" << s.edges << ",\"cycles\":" << s.cycles
      << ",\"deadItems\":" << s.dead << ",\"weaknesses\":" << s.weak << ",\"strengths\":" << s.strong
      << ",\"score\":" << s.score << "},\"languages\":[{\"name\":\"Python\",\"files\":" << s.pyFiles << ",\"lines\":" << pyLines
      << "},{\"name\":\"JavaScript\",\"files\":" << s.jsFiles << ",\"lines\":" << jsLines
      << "},{\"name\":\"Other\",\"files\":" << P.projectOtherPaths.size() << ",\"lines\":0,\"used\":" << P.resources.size() << "}]"
      << ",\"categories\":[";
    for (size_t c = 0; c < kCategories.size(); c++) o << (c ? "," : "") << "{\"name\":" << q(kCategories[c]) << ",\"score\":" << S.proj[c] << "}";
    o << "],\"files\":[";
    for (size_t i = 0; i < P.files.size(); i++) {
        const FileInfo& f = P.files[i];
        o << (i ? "," : "") << "{\"path\":" << q(f.path) << ",\"lang\":" << q(langName(f.lang)) << ",\"lines\":" << f.lex.totalLines
          << ",\"functions\":" << len(f.funcs) << ",\"classes\":" << len(f.classes)
          << ",\"dependsOn\":" << paths(P.dependsOn[i]) << ",\"usedBy\":" << paths(P.usedBy[i])
          << ",\"score\":" << P.score[i] << ",\"cats\":[";
        for (size_t c = 0; c < 5; c++) o << (c ? "," : "") << P.catScore[i][c];
        o << "],\"rating\":" << q(P.rating[i]) << ",\"entry\":" << b(f.isEntry)
          << ",\"test\":" << b(f.isTest) << ",\"deadFile\":" << b(deadFiles.count(f.path) > 0)
          << ",\"cycle\":" << P.cycleId[i] << "}";
    }
    o << "],\"resources\":[";
    for (size_t i = 0; i < P.resources.size(); i++) {
        const ResourceFile& r = P.resources[i];
        o << (i ? "," : "") << "{\"path\":" << q(r.path) << ",\"usedBy\":" << paths(r.usedBy) << "}";
    }
    o << "],\"dead\":[";
    for (size_t i = 0; i < P.dead.size(); i++) {
        const DeadItem& d = P.dead[i];
        o << (i ? "," : "") << "{\"file\":" << q(d.file) << ",\"line\":" << d.line << ",\"endLine\":" << d.endLine << ",\"kind\":" << q(d.kind)
          << ",\"name\":" << q(d.name) << ",\"reason\":" << q(d.reason) << ",\"lang\":" << q(d.lang) << "}";
    }
    o << "],\"findings\":[";
    for (size_t i = 0; i < P.findings.size(); i++) {
        const Finding& f = P.findings[i];
        const RuleDef* r = findRule(f.rule);
        o << (i ? "," : "") << "{\"id\":" << i << ",\"file\":" << q(f.file) << ",\"line\":" << f.line << ",\"kind\":" << q(f.kind)
          << ",\"severity\":" << q(f.severity) << ",\"rule\":" << q(f.rule) << ",\"title\":" << q(r ? r->title : f.rule.c_str())
          << ",\"message\":" << q(f.message) << ",\"suggestion\":" << q(f.suggestion) << ",\"category\":" << q(f.category)
          << ",\"points\":" << f.points << ",\"why\":" << q(f.why) << ",\"evidence\":" << q(f.evidence) << ",\"lang\":" << q(f.lang) << "}";
    }
    o << "],\"rules\":[";
    truth firstRule = yes;
    for (const RuleDef& r : kRules) {
        o << (firstRule ? "" : ",") << "{\"id\":" << q(r.id) << ",\"title\":" << q(r.title) << ",\"category\":" << q(r.category)
          << ",\"low\":" << r.low << ",\"med\":" << r.med << ",\"high\":" << r.high << ",\"why\":" << q(r.why) << "}";
        firstRule = no;
    }
    o << "],\"impact\":{\"linesNow\":" << I.linesNow << ",\"linesRemoved\":" << I.linesRemoved << ",\"rows\":[";
    for (size_t i = 0; i < I.rows.size(); i++) {
        const ImpactRow& r = I.rows[i];
        o << (i ? "," : "") << "{\"label\":" << q(r.label) << ",\"unit\":" << q(r.unit) << ",\"now\":" << r.now << ",\"safe\":" << r.safe << ",\"best\":" << r.best << "}";
    }
    o << "],\"notes\":[";
    for (size_t i = 0; i < I.notes.size(); i++) o << (i ? "," : "") << "{\"area\":" << q(I.notes[i].area) << ",\"message\":" << q(I.notes[i].message) << "}";
    o << "]},\"limits\":["
      << q("The parsers are written by hand and recognise patterns, so unusual syntax can be missed.") << ","
      << q("Dead code is reported as possibly unused: code reached by name at run time (getattr, eval, require with a variable) cannot be seen.") << ","
      << q("Exports of entry or library files are not reported, because outside code may use them.") << ","
      << q("Impact numbers are estimates from the scan; the analyzer never runs or changes the code.") << "]}";
    give o.str();
}

// ---------------------------------------------------------------- HTML page
func writeHtml(const Project& P, const text& when_made) -> text {
    text json = writeJson(P, when_made);
    text safe = replace_all(replace_all(json, "</", "<\\/"), "<!--", "<\\!--");     // keep the data from closing the script tag
    ostringstream o;
    o << "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
      << "<title>Analysis: " << htmlEscape(P.name) << "</title><style>" << kPageCss << "</style></head><body>"
      << kPageBody << "<script id=\"data\" type=\"application/json\">" << safe << "</script><script>" << kPageJs1 << kPageJs2 << kPageJs3 << "</script></body></html>";
    give o.str();
}
