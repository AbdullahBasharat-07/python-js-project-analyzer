"""Runs the analyzer on the sample projects and checks the expected results.
Usage (from the project folder):  python tests/run_tests.py [path to analyzer]"""
import json, os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "bin", "analyzer.exe" if os.name == "nt" else "analyzer")
failed = 0

def scan(project):
    out = tempfile.mkdtemp()
    subprocess.run([EXE, os.path.join(ROOT, project), out], check=True, capture_output=True)
    return json.load(open(os.path.join(out, "report.json"), encoding="utf-8"))

def check(name, cond):
    global failed
    print(("PASS  " if cond else "FAIL  ") + name)
    failed += 0 if cond else 1

def dead(r, kind, name, file=None):
    return any(d["kind"] == kind and d["name"] == name and (file is None or d["file"] == file) for d in r["dead"])

def deps(r, a, b):
    f = next((x for x in r["files"] if x["path"] == a), None)
    return bool(f) and b in f["dependsOn"]

def rule(r, rl, file=None):
    return any(f["rule"] == rl and (file is None or f["file"] == file) for f in r["findings"])

# ---------------- JavaScript project
r = scan("sample_js_project")
check("JS: 8 JavaScript files found, no Python", r["languages"][1]["files"] == 8 and r["languages"][0]["files"] == 0)
check("JS: require() with a folder (./utils) resolves to utils/index.js", deps(r, "src/index.js", "src/utils/index.js"))
check("JS: ES import with extension resolves across folders", deps(r, "src/services/api.js", "src/services/cache.js"))
check("JS: ../ import resolves (api.js -> utils/format.js)", deps(r, "src/services/api.js", "src/utils/format.js"))
check("JS: circular dependency api.js <-> cache.js found", deps(r, "src/services/cache.js", "src/services/api.js") and r["summary"]["cycles"] == 1)
check("JS: unused file found (legacy/old.js)", dead(r, "file", "src/legacy/old.js"))
check("JS: unused function found (tangled)", dead(r, "function", "tangled"))
check("JS: unused method found", dead(r, "method", "ApiClient.neverCalledMethod"))
check("JS: unused import found", dead(r, "import", "unusedImport"))
check("JS: unreachable code found", dead(r, "unreachable", "1 statement"))
check("JS: function used through a re-export is NOT dead (formatPrice)", not dead(r, "function", "formatPrice"))
check("JS: exported and imported class is NOT dead (ApiClient)", not dead(r, "class", "ApiClient"))
check("JS: test file functions are not reported", not any(d["file"].startswith("tests/") for d in r["dead"]))
check("JS: json and html files used by code shown as dependencies", {x["path"] for x in r["resources"]} == {"src/config/settings.json", "data/template.html"})
check("JS: unused json file is NOT shown", all(x["path"] != "data/unused.json" for x in r["resources"]))
for rl in ["eval-use", "inner-html", "empty-catch", "no-var", "loose-equality", "deep-nesting", "circular-dependency"]:
    check("JS rule fires: " + rl, rule(r, rl))
check("JS: every finding has points, a reason and a category", all(f["why"] and f["category"] and "points" in f for f in r["findings"]))

# ---------------- mixed project: Python + JavaScript + other files
m = scan("sample_mixed_project")
check("Mixed: Python imports across folders (main.py -> core/engine.py)", deps(m, "app/main.py", "app/core/engine.py"))
check("Mixed: Python starts a Node script (main.py -> tools/build.js)", deps(m, "app/main.py", "tools/build.js"))
check("Mixed: Node starts a Python script (build.js -> scripts/report.py)", deps(m, "tools/build.js", "scripts/report.py"))
check("Mixed: JS requires JS (build.js -> helper.js)", deps(m, "tools/build.js", "tools/helper.js"))
check("Mixed: file used by the other language is not reported dead", not dead(m, "file", "scripts/report.py") and not dead(m, "file", "tools/build.js"))
check("Mixed: unused JavaScript file reported", dead(m, "file", "tools/orphan.js"))
check("Mixed: unused Python function reported", dead(m, "function", "never_used"))
check("Mixed: json and css used by code appear as dependencies", {x["path"] for x in m["resources"]} == {"data/config.json", "web/style.css"})
check("Mixed: other-language files get no analysis", all(not f["file"].endswith((".json", ".css")) for f in m["findings"]) and all(not d["file"].endswith((".json", ".css")) for d in m["dead"]))

# ---------------- Python projects (must behave as before)
p = scan("sample_project")
check("Python: sample_project keeps 10 files, 14 dependencies, 8 dead items", (p["summary"]["files"], p["summary"]["dependencies"], p["summary"]["deadItems"]) == (10, 14, 8))
n = scan("sample_nested_project")
check("Python: nested folders are scanned (17 files)", n["summary"]["files"] == 17)
check("Python: files in skipped folders (venv, dist, ...) are ignored", all("should_skip" not in f["path"] for f in n["files"]))

# ---------------- score sanity
for name, rep in [("JS", r), ("Mixed", m), ("Python", p), ("Nested", n)]:
    check(name + ": scores are between 0 and 100", all(0 <= f["score"] <= 100 for f in rep["files"]) and 0 <= rep["summary"]["score"] <= 100)
check("Impact: overall score after clean-up is not lower than now (small averaging effects allowed: 1 point)", all(row["safe"] >= row["now"] - 1 for row in r["impact"]["rows"] if row["label"].startswith("Overall")))
check("Impact: best case is never below the clean-up result", all(row["best"] >= row["safe"] for row in r["impact"]["rows"] if row["label"].startswith(("Overall", "Score"))))

print("\n%d check(s) failed" % failed if failed else "\nAll checks passed")
sys.exit(1 if failed else 0)
