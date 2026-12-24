#!/bin/sh
# Builds the analyzer (and the terminal tool) from source. Needs g++.
mkdir -p bin && g++ -std=c++17 -O2 src/analyzer.cpp -o bin/analyzer && g++ -std=c++17 -O2 src/show.cpp -o bin/show && echo "Built bin/analyzer and bin/show"
