@echo off
rem One click: builds analyzer.exe, copies it into the extension, and packages the VSIX.
rem Needs g++ (MinGW-w64) and Node.js. Run it from this folder.
call build.bat
if errorlevel 1 exit /b 1
if not exist vscode-extension\bin mkdir vscode-extension\bin
copy /Y bin\analyzer.exe vscode-extension\bin\analyzer.exe >nul
cd vscode-extension
call npx --yes @vscode/vsce package --allow-missing-repository --no-dependencies
cd ..
echo.
echo Done. Install vscode-extension\python-project-analyzer-1.1.0.vsix (Extensions ^> ... ^> Install from VSIX).
