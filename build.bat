@echo off
rem Builds analyzer.exe and show.exe from source. Needs g++ (MinGW-w64), see README.txt.
if not exist bin mkdir bin
g++ -std=c++17 -O2 -static src\analyzer.cpp -o bin\analyzer.exe
if errorlevel 1 (echo Build failed. Is g++ installed? & exit /b 1)
g++ -std=c++17 -O2 -static src\show.cpp -o bin\show.exe
if errorlevel 1 (echo show.exe build failed & exit /b 1)
echo Built bin\analyzer.exe and bin\show.exe
