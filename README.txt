PYTHON + JAVASCRIPT PROJECT ANALYZER  (version 1.1)
===================================================
A VS Code extension that scans a whole project (Python AND JavaScript, any folder depth) and shows:
  1. Dependencies  - interactive graph + tables. Python <-> Python, JavaScript <-> JavaScript and
                     Python <-> JavaScript (e.g. subprocess.run(["node","x.js"])). Files of other languages
                     (JSON, CSS, HTML, scripts, ...) appear ONLY when a Python or JavaScript file uses them.
  2. Dead code     - unused functions, classes, methods, imports, unreachable code, files nobody uses
  3. Scores        - every file and the project get 0-100 (cleanliness, maintainability, complexity, safety,
                     structure). Every strength/weakness has: rule, points, why it matters, evidence line, fix.
  4. Impact        - what the scores and the code size look like after applying the suggestions
It only READS your code. It never runs or changes it.
The analyzer is written in our own language MixLang (src/mylang.h).

CHANGES IN VERSION 1.1
----------------------
  * JavaScript support (.js .mjs .cjs .jsx): own lexer (lexer_js.h) and parser (parser_js.h), shared analysis
  * Other-language files that Python/JavaScript code uses are shown in the graph only (no analysis on them)
  * Scoring with reasons (scoring.h) and "How scoring works" page; evidence line for every finding
  * Impact section (scoring.h buildImpact) at the end of the report, verified by tests/verify_impact.py
  * New dashboard (report.h + report_page.h): score rings, language chart, zoomable graph, searchable tables,
    detail panel, dark/light mode, Export JSON, Save as PDF (print styles)
  * Python behaviour is unchanged (same files, dependencies, dead code and findings as version 1.0)
  * MixLang: one small helper added, clip(text, n), used to shorten the evidence lines

SETUP  (Windows, once, about 3 minutes)
---------------------------------------
  Needs: VS Code, g++ (MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc), Node.js (only to package the extension),
         Git (only for analysing a GitHub link).
  1. Open a terminal in this folder and run:   rebuild_all.bat
     It builds bin\analyzer.exe and bin\show.exe, copies the exe into the extension and creates
     vscode-extension\python-project-analyzer-1.1.0.vsix
  2. VS Code -> Extensions (Ctrl+Shift+X) -> "..." menu -> Install from VSIX -> choose that file -> Reload.
  (The old analyzer.exe and .vsix were removed on purpose: they only knew Python.)

RUN IN VS CODE
--------------
  Open a project folder: the scan starts by itself and the report opens in a tab.
    - click a file / line in the report: it opens in the editor at that line
    - dead code is faded or underlined in the editor, serious problems show as warnings
    - the report refreshes when you save a .py or .js file
    - status bar button "Analyze Project" scans again
  GitHub project: Ctrl+Shift+P -> "Project Analyzer: Analyze a GitHub Repository" -> paste the link
  (it is downloaded with git clone --depth 1 into VS Code's storage and scanned like a normal folder)

RUN WITHOUT VS CODE
-------------------
  bin\analyzer.exe sample_js_project out
  bin\analyzer.exe sample_mixed_project out
  bin\analyzer.exe https://github.com/user/repo out        (needs Git)
  start msedge "%cd%\out\report.html"                      (open the report in Edge)
  Ready examples: sample_output\report.html (JavaScript), sample_output_mixed\report.html (mixed)

TERMINAL TABLES FOR THE DEMO
----------------------------
  bin\show.exe sample_js_project src\index.js      tokens of one file, symbol table, dependencies,
  bin\show.exe sample_mixed_project app\main.py    dead code and weaknesses as tables

TESTS
-----
  python tests\run_tests.py                           39 automatic checks on the three sample projects
  python tests\verify_impact.py sample_js_project     removes the dead code from a COPY, scans again and
                                                      compares the real result with the estimate

SAMPLE PROJECTS
---------------
  sample_project, sample_nested_project   Python (nested folders, relative imports, skipped folders)
  sample_js_project                       JavaScript (require, ES modules, re-exports, a cycle, risky code)
  sample_mixed_project                    Python + JavaScript + JSON/CSS, Python starts Node and back

HOW IT MAPS TO COMPILER CONSTRUCTION
------------------------------------
  src/lexer.h, lexer_js.h     Lexical analysis   - source text -> tokens (one lexer per language)
  src/parser.h, parser_js.h   Syntax analysis    - tokens -> imports, exports, functions, classes, nesting, complexity
  src/analysis.h, analysis_js.h  Symbol table, dependency graph (Tarjan cycles), dead code, strength/weakness rules
  src/scoring.h               Scoring + impact   - points, categories, reasons, project score, before/after estimate
  src/report.h, report_page.h Output             - report.json and report.html (dashboard)
  src/pipeline.h              runs every step in order
  src/analyzer.cpp            main program (reads files, calls the pipeline, writes the report)
  src/mylang.h                the MixLang language (C++ + Python mixture)
  src/show.cpp                demo tool: tokens / symbol table / dependencies as terminal tables
  vscode-extension/           thin JavaScript layer: starts analyzer.exe and shows the report in VS Code

LIMITS 
------------------------------
  * Both parsers are hand written and recognise patterns, so unusual syntax can be missed.
    JavaScript: TypeScript (.ts/.tsx) is not analysed; template/regex edge cases and eval-built code are not followed.
  * Dependencies are counted between the project's OWN files, not outside libraries (node_modules, pip packages).
  * Dead code is "possibly unused": code reached by name at run time (getattr, require with a variable) cannot be seen.
    Exports of entry/library files (index.js, package.json main) are not reported, because outside code may use them.
  * Impact numbers are ESTIMATES. "After clean-up" was verified (lines exact, scores within about 1 point);
    "Best case" assumes every weakness is fixed and is an upper limit. The analyzer cannot measure speed.
  * Scores are rule-based (see "How scoring works" in the report), not a universal quality measure.

License
------------------------------

Copyright © 2026 Abdullah Basharat and Sheikh Abdullah Amir.

This project is dual-licensed under:

- [MIT License](./LICENSE)
- [GNU General Public License v3.0](./LICENSE-GPL)

Users may choose either license.
