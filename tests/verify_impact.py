"""Checks the "Impact of Suggested Changes" estimate against reality.
 1. scans a project and reads the estimate for "after dead-code clean-up"
 2. removes the reported dead code from a COPY of the project (your files are never touched)
 3. checks the cleaned copy still parses (python -m py_compile / node --check)
 4. scans the cleaned copy again and prints estimate vs actual.
Usage:  python tests/verify_impact.py <project folder> [path to analyzer]"""
import json, os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
project = os.path.abspath(sys.argv[1])
EXE = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "bin", "analyzer.exe" if os.name == "nt" else "analyzer")

def scan(folder):
    out = tempfile.mkdtemp()
    subprocess.run([EXE, folder, out], check=True, capture_output=True)
    return json.load(open(os.path.join(out, "report.json"), encoding="utf-8"))

def row(rep, label):
    return next(r for r in rep["impact"]["rows"] if r["label"] == label)

def drop_names(line, names):
    """removes unused names from an import line; returns the new line, '' to delete it, or None if unsure"""
    s = line.strip()
    m = re.match(r"^(from\s+[\w.]+\s+import\s+)([\w\s,]+)$", s)
    if m:
        keep = [p.strip() for p in m.group(2).split(",") if p.strip().split(" as ")[0].strip() not in names]
        return "" if not keep else m.group(1) + ", ".join(keep)
    m = re.match(r"^import\s+([\w.\s,]+)$", s)
    if m:
        keep = [p.strip() for p in m.group(1).split(",") if p.strip() not in names and p.strip().split(" as ")[-1] not in names]
        return "" if not keep else "import " + ", ".join(keep)
    m = re.match(r"^(import\s+)(\w+)(\s+from\s+['\"].+['\"];?)$", s)
    if m and m.group(2) in names:
        return ""
    m = re.match(r"^(import\s+(?:\w+\s*,\s*)?\{)([^}]*)(\}\s+from\s+['\"].+['\"];?)$", s)
    if m:
        keep = [p.strip() for p in m.group(2).split(",") if p.strip() and p.strip().split(" as ")[-1] not in names]
        return "" if not keep else m.group(1) + " " + ", ".join(keep) + " " + m.group(3)
    m = re.match(r"^(?:const|let|var)\s+(\w+)\s*=\s*require\(.+\);?$", s)
    if m and m.group(1) in names:
        return ""
    m = re.match(r"^((?:const|let|var)\s*\{)([^}]*)(\}\s*=\s*require\(.+\);?)$", s)
    if m:
        keep = [p.strip() for p in m.group(2).split(",") if p.strip() and p.strip().split(":")[-1].strip() not in names]
        return "" if not keep else m.group(1) + " " + ", ".join(keep) + " " + m.group(3)
    return None

before = scan(project)
copy = os.path.join(tempfile.mkdtemp(), "cleaned")
shutil.copytree(project, copy)
removed_files = {d["file"] for d in before["dead"] if d["kind"] == "file"}
for f in removed_files:
    os.remove(os.path.join(copy, f))

by_file = {}
for d in before["dead"]:
    if d["file"] not in removed_files:
        by_file.setdefault(d["file"], []).append(d)

not_removed = 0
for f, items in by_file.items():
    path = os.path.join(copy, f)
    lines = open(path, encoding="utf-8").read().split("\n")
    kill = set()
    import_names = {}
    for d in items:
        if d["kind"] == "import":
            import_names.setdefault(d["line"], set()).add(d["name"])
            continue
        start = d["line"]
        while f.endswith(".py") and start > 1 and lines[start - 2].strip().startswith("@"):
            start -= 1                                   # decorators belong to the function
        kill.update(range(start, d["endLine"] + 1))
    for ln, names in import_names.items():
        new = drop_names(lines[ln - 1], names)
        if new is None:
            not_removed += 1
        elif new == "":
            kill.add(ln)
        else:
            lines[ln - 1] = new
    lines = [l for i, l in enumerate(lines, 1) if i not in kill]
    open(path, "w", encoding="utf-8").write("\n".join(lines))

# the cleaned copy must still be valid code
broken = 0
for dp, dn, fn in os.walk(copy):
    for name in fn:
        p = os.path.join(dp, name)
        if name.endswith(".py"):
            ok = subprocess.run([sys.executable, "-m", "py_compile", p], capture_output=True).returncode == 0
        elif name.endswith((".js", ".cjs")) and shutil.which("node"):
            ok = subprocess.run(["node", "--check", p], capture_output=True).returncode == 0
        else:
            continue
        if not ok:
            broken += 1
            print("  syntax problem after clean-up:", os.path.relpath(p, copy))

after = scan(copy)
print("Project:", os.path.basename(project))
print("%-30s %10s %12s %10s" % ("Measure", "estimate", "actual", "difference"))
for label in ["Lines of code", "Dead code items", "Unused files", "Unused imports", "Overall score",
              "Score: cleanliness", "Score: maintainability", "Score: complexity", "Score: safety", "Score: structure"]:
    est = row(before, label)["safe"]
    act = {"Lines of code": after["summary"]["lines"], "Dead code items": after["summary"]["deadItems"],
           "Unused files": sum(1 for d in after["dead"] if d["kind"] == "file"),
           "Unused imports": sum(1 for d in after["dead"] if d["kind"] == "import"),
           "Overall score": after["summary"]["score"]}.get(label)
    if act is None:
        act = next(c["score"] for c in after["categories"] if "Score: " + c["name"] == label)
    print("%-30s %10s %12s %10s" % (label, est, act, round(act - est, 1)))
print("\nDead items before: %d, after clean-up: %d (new ones appear when removed code was the only user of something: run again)" % (before["summary"]["deadItems"], after["summary"]["deadItems"]))
print("Imports that could not be edited automatically: %d. Files with syntax problems after clean-up: %d" % (not_removed, broken))
sys.exit(1 if broken else 0)
