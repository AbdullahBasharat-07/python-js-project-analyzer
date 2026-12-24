# Python & JavaScript Project Analyzer

Scans a whole project (Python and JavaScript, any folder depth) and shows, inside VS Code:

- an interactive **dependency graph** (colour per language). Files of other languages (JSON, CSS, HTML, scripts, ...) appear in the graph only when Python or JavaScript code uses them
- **dead code**: unused functions, classes, methods, imports, unreachable code and files nobody imports
- **scores out of 100** for every file and the project (cleanliness, maintainability, complexity, safety, structure). Click any strength or weakness to see the rule, the evidence line, why it matters and the fix
- **impact of the suggestions**: how the scores and the code size change if they are applied

Open a folder and the scan starts by itself, or use the **Analyze Project** status bar button, or the commands
*Project Analyzer: Scan Project* / *Analyze a GitHub Repository*. The analysis only reads your code; it never runs or changes it.
