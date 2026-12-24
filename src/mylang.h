// ============================================================
//  mylang.h  -  MixLang
//  Our own language, declared completely in this one header file.
//  It MIXES two languages:
//     C++     -> types, program structure, control flow, compiling
//     Python  -> elif, and/or/not, range, print, input, len, sum,
//                string helpers (split, join, strip, ...)
//  A program uses it with:   #include "mylang.h"
//  Compile with:             g++ -std=c++17 program.cpp -o program
// ============================================================
#pragma once
#include <algorithm>
#include <iostream>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>
using namespace std;

// ---------- 1. DATA TYPES ----------
#define whole      int            // int
#define decimal    double         // double
#define letter     char           // char
#define text       string         // string
#define truth      bool           // bool
#define nothing    void           // void
#define listof     vector         // vector (Python list)

// ---------- 2. PROGRAM STRUCTURE ----------
#define start      int main()                                 // program start
#define start_args int main(int argc, char** argv)            // program start with command-line arguments
#define func       auto           // func add(whole a, whole b) -> whole { ... }
#define give       return         // return

// ---------- 3. CONDITIONS ----------
#define when       if             // if
#define elif       else if        // else if   (from Python)
#define otherwise  else           // else
#define yes        true           // true
#define no         false          // false

// ---------- 4. LOOPS ----------
#define during     while          // while
#define stop       break          // break
#define skip       continue       // continue
#define pass       ((void)0)      // do nothing (from Python)
//   each(i, n)        ==  Python: for i in range(n)
//   foreach(x, list)  ==  Python: for x in list
#define each(v, ...) for (auto v : range(__VA_ARGS__))
#define foreach(v, c) for (auto& v : c)

// ---------- 5. LOGICAL WORDS (from Python) ----------
// and, or, not already work in C++, so they are part of MixLang as they are:
//     when (a > 1 and b < 5 or not c)

// ---------- 6. INPUT / OUTPUT ----------
#define take       cin >>         // input  (like cin >>)
#define say        cout <<        // output (like cout <<)
#define newline    "\n"

// ============================================================
//  7. PYTHON-STYLE FUNCTIONS (written in C++)
// ============================================================

// range(n)  /  range(a, b)  /  range(a, b, step)
inline listof<int> range(int a, int b, int step = 1) {
    listof<int> r;
    if (step > 0) for (int i = a; i < b; i += step) r.push_back(i);
    else if (step < 0) for (int i = a; i > b; i += step) r.push_back(i);
    return r;
}
inline listof<int> range(int n) { return range(0, n); }

// print(a, b, c)  - prints values separated by spaces, then a new line
inline nothing print() { cout << "\n"; }
template <class T, class... R>
nothing print(const T& first, const R&... rest) {
    cout << first;
    ((cout << ' ' << rest), ...);
    cout << "\n";
}

// ask("prompt")  - reads one line of text
inline text ask(const text& prompt = "") {
    cout << prompt;
    text s;
    getline(cin, s);
    return s;
}

// len(x)   sum(x)   sorted(x)   has(list, item)
template <class C> whole len(const C& c) { return (whole)c.size(); }
template <class C> auto sum(const C& c) {
    return accumulate(c.begin(), c.end(), typename C::value_type(0));
}
template <class C> C sorted(C c) { sort(c.begin(), c.end()); return c; }
template <class C, class T> truth has(const C& c, const T& item) {
    return find(c.begin(), c.end(), item) != c.end();
}

// ---- text helpers (like Python str methods) ----
template <class T> text str(const T& v) { ostringstream o; o << v; return o.str(); }
inline whole to_int(const text& s) { return stoi(s); }

inline text lower(text s) { for (auto& c : s) c = (letter)tolower((unsigned char)c); return s; }
inline text upper(text s) { for (auto& c : s) c = (letter)toupper((unsigned char)c); return s; }
inline text strip(const text& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == text::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}
inline truth startswith(const text& s, const text& p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }
inline truth endswith(const text& s, const text& p) { return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0; }
inline truth contains(const text& s, const text& sub) { return s.find(sub) != text::npos; }
inline text replace_all(text s, const text& from, const text& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != text::npos) { s.replace(pos, from.size(), to); pos += to.size(); }
    return s;
}
inline listof<text> split(const text& s, const text& sep) {
    listof<text> out;
    size_t pos = 0, hit;
    while ((hit = s.find(sep, pos)) != text::npos && !sep.empty()) { out.push_back(s.substr(pos, hit - pos)); pos = hit + sep.size(); }
    out.push_back(s.substr(pos));
    return out;
}
inline listof<text> words(const text& s) {      // split on any whitespace
    listof<text> out; text cur;
    for (letter c : s) {
        if (isspace((unsigned char)c)) { if (!cur.empty()) { out.push_back(cur); cur.clear(); } }
        else cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
inline text join(const listof<text>& parts, const text& sep) {
    text out;
    for (size_t i = 0; i < parts.size(); i++) { if (i) out += sep; out += parts[i]; }
    return out;
}

// clip("a long sentence", 8) -> "a lon..."   (used to shorten code lines shown in the report)
inline text clip(const text& s, size_t n) { return s.size() <= n ? s : s.substr(0, n > 3 ? n - 3 : n) + "..."; }
