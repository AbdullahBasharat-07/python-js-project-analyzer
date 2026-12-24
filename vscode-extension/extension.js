// extension.js - the thin VS Code layer of the Python + JavaScript Project Analyzer.
// The real analysis is done by the analyzer program (written in MixLang).
// This file only starts it, then shows its results inside VS Code.
const vscode = require('vscode');
const cp = require('child_process');
const crypto = require('crypto');
const fs = require('fs');
const path = require('path');

let diagnostics;   // underlines in the editor (dead code, serious weaknesses)
let panel;         // the report window
let lastRoot = ''; // folder of the analysed project, used to open files from the report
let busy = false;
let timer;

// path of the analyzer program: a custom one from settings, or the one inside the extension
function analyzerPath(context) {
  const custom = vscode.workspace.getConfiguration('pyAnalyzer').get('analyzerPath');
  if (custom) return custom;
  return path.join(context.extensionPath, 'bin', process.platform === 'win32' ? 'analyzer.exe' : 'analyzer');
}

// run the analyzer; it writes report.json and report.html into outDir
function runAnalyzer(context, target, outDir) {
  return new Promise((resolve, reject) => {
    const exe = analyzerPath(context);
    if (!fs.existsSync(exe)) return reject(new Error('Analyzer program not found: ' + exe + '. Run rebuild_all.bat (Windows) or build.sh once, or set pyAnalyzer.analyzerPath in the settings.'));
    if (process.platform !== 'win32') { try { fs.chmodSync(exe, 0o755); } catch (e) { /* ignore */ } }
    fs.mkdirSync(outDir, { recursive: true });
    cp.execFile(exe, [target, outDir], { maxBuffer: 50 * 1024 * 1024, timeout: 10 * 60 * 1000 }, (err, stdout, stderr) => {
      if (err) return reject(new Error((stderr || err.message).trim()));
      resolve();
    });
  });
}

// underline dead code and serious problems in the editor
function showDiagnostics(data) {
  const byFile = new Map();
  const add = (file, line, message, severity, unused) => {
    const uri = vscode.Uri.file(path.join(data.root, file));
    const range = new vscode.Range(Math.max(line - 1, 0), 0, Math.max(line - 1, 0), Number.MAX_SAFE_INTEGER);
    const d = new vscode.Diagnostic(range, message, severity);
    d.source = 'Project Analyzer';
    if (unused) d.tags = [vscode.DiagnosticTag.Unnecessary];
    if (!byFile.has(uri.toString())) byFile.set(uri.toString(), { uri, list: [] });
    byFile.get(uri.toString()).list.push(d);
  };
  for (const d of data.dead) {
    const faded = d.kind === 'import' || d.kind === 'unreachable';
    add(d.file, d.line, 'Possibly unused ' + d.kind + ': ' + d.name + ' - ' + d.reason,
        faded ? vscode.DiagnosticSeverity.Hint : vscode.DiagnosticSeverity.Information, faded);
  }
  for (const f of data.findings) {
    if (f.kind === 'weakness' && f.severity === 'HIGH' && f.file !== '(project)') {
      add(f.file, f.line, f.message + '. Suggestion: ' + f.suggestion, vscode.DiagnosticSeverity.Warning, false);
    }
  }
  diagnostics.clear();
  for (const e of byFile.values()) diagnostics.set(e.uri, e.list);
}

// show the HTML report in a VS Code tab
function showReport(outDir) {
  const data = JSON.parse(fs.readFileSync(path.join(outDir, 'report.json'), 'utf8'));
  const html = fs.readFileSync(path.join(outDir, 'report.html'), 'utf8');
  lastRoot = data.root;
  showDiagnostics(data);
  if (!panel) {
    panel = vscode.window.createWebviewPanel('pyAnalyzer', 'Project Analysis',
      { viewColumn: vscode.ViewColumn.Active, preserveFocus: true }, { enableScripts: true, retainContextWhenHidden: true });
    panel.onDidDispose(() => { panel = undefined; });
    // clicking a file in the report opens it in the editor
    panel.webview.onDidReceiveMessage(async (m) => {
      const doc = await vscode.workspace.openTextDocument(vscode.Uri.file(path.join(lastRoot, m.file)));
      const pos = new vscode.Range(Math.max(m.line - 1, 0), 0, Math.max(m.line - 1, 0), 0);
      await vscode.window.showTextDocument(doc, { selection: pos });
    });
  }
  panel.title = 'Analysis: ' + data.project;
  panel.webview.html = html;
}

async function analyze(context, target, outDir) {
  if (busy) return;
  busy = true;
  try {
    await vscode.window.withProgress({ location: vscode.ProgressLocation.Window, title: 'Scanning project (Python and JavaScript)...' },
      () => runAnalyzer(context, target, outDir));
    showReport(outDir);
  } catch (e) {
    vscode.window.showErrorMessage('Project Analyzer: ' + e.message);
  } finally {
    busy = false;
  }
}

function reportFolder(context, key) {
  return path.join(context.globalStorageUri.fsPath, 'reports', crypto.createHash('sha1').update(key).digest('hex').slice(0, 10));
}

function scanWorkspace(context) {
  const folders = vscode.workspace.workspaceFolders;
  if (!folders || folders.length === 0) {
    vscode.window.showInformationMessage('Open a project folder with Python or JavaScript files first (File > Open Folder).');
    return;
  }
  const root = folders[0].uri.fsPath;
  return analyze(context, root, reportFolder(context, root));
}

async function scanGithub(context) {
  const link = await vscode.window.showInputBox({
    prompt: 'GitHub repository link (Git must be installed)',
    placeHolder: 'https://github.com/user/repository',
    validateInput: (v) => (/^https?:\/\//.test(v) ? undefined : 'Enter a link that starts with https://')
  });
  if (link) return analyze(context, link.trim(), reportFolder(context, link.trim()));
}

function activate(context) {
  diagnostics = vscode.languages.createDiagnosticCollection('pyAnalyzer');
  const button = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 0);
  button.text = '$(graph) Analyze Project';
  button.tooltip = 'Scan this project (Python and JavaScript)';
  button.command = 'pyAnalyzer.scan';
  button.show();
  context.subscriptions.push(diagnostics, button,
    vscode.commands.registerCommand('pyAnalyzer.scan', () => scanWorkspace(context)),
    vscode.commands.registerCommand('pyAnalyzer.scanGithub', () => scanGithub(context)),
    // keep an open report up to date when a Python or JavaScript file is saved
    vscode.workspace.onDidSaveTextDocument((doc) => {
      if (!panel || !['python', 'javascript', 'javascriptreact'].includes(doc.languageId)) return;
      clearTimeout(timer);
      timer = setTimeout(() => scanWorkspace(context), 3000);
    }));
  if (vscode.workspace.getConfiguration('pyAnalyzer').get('autoScan')) scanWorkspace(context);
}

function deactivate() { clearTimeout(timer); }

module.exports = { activate, deactivate };
