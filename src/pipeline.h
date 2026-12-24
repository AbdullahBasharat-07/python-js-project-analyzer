// pipeline.h - runs every analysis step in order (Python and JavaScript together)
#pragma once
#include "common.h"
#include "analysis.h"
#include "analysis_js.h"
#include "scoring.h"

func runAnalysis(Project& P) -> nothing {
    buildModuleNames(P);        // Python module table
    classifyFiles(P);           // Python: entry / test files
    classifyJsFiles(P);         // JavaScript: entry / test files
    buildDependencies(P);       // Python imports
    buildJsDependencies(P);     // JavaScript import / require
    resolveResources(P);        // files used by path: other languages, and Python <-> JavaScript
    findCycles(P);
    findDeadCode(P);            // Python
    findJsDeadCode(P);          // JavaScript
    makeFindings(P);            // shared rules + Python rules
    makeJsFindings(P);          // JavaScript rules
    assignScoring(P);           // points, categories, reasons, evidence

    // overall score of every file
    size_t n = P.files.size();
    listof<char> allFinding(P.findings.size(), 1), allFile(n, 1);
    ScoreSet S = scoreProject(P, allFinding, allFile);
    P.score = S.file;
    P.catScore = S.cat;
    P.rating.assign(n, "Good");
    for (size_t i = 0; i < n; i++) P.rating[i] = P.score[i] >= 85 ? "Good" : (P.score[i] >= 65 ? "Fair" : "Needs work");
}
