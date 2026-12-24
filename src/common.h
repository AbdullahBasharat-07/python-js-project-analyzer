// common.h - shared includes and small helpers.
// Standard headers come FIRST, then our language header (mylang.h),
// so the language macros can never disturb the standard library.
#pragma once
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "mylang.h"

namespace fs = std::filesystem;

// joins parts[from..to) with dots: ("a","b","c") -> "a.b.c"
func joinPart(const listof<text>& parts, size_t from, size_t to) -> text {
    give join(listof<text>(parts.begin() + min(from, parts.size()), parts.begin() + min(to, parts.size())), ".");
}

func dirOf(const text& path) -> text {
    size_t p = path.rfind('/');
    give p == text::npos ? text() : path.substr(0, p);
}

func baseName(const text& path) -> text {
    size_t p = path.rfind('/');
    give p == text::npos ? path : path.substr(p + 1);
}

// normalizes slashes and resolves "." / ".." segments relative to a POSIX path
func normalizePosixPath(text raw, truth& escapedRoot) -> text {
    escapedRoot = no;
    for (letter& c : raw) when (c == '\\') c = '/';
    listof<text> segs;
    for (const text& part : split(raw, "/")) {
        when (part.empty() or part == ".") skip;
        when (part == "..") {
            when (segs.empty()) { escapedRoot = yes; give ""; }
            segs.pop_back();
        } otherwise segs.push_back(part);
    }
    give join(segs, "/");
}

// parent directory of a POSIX path; sets escapedRoot if already at project root
func parentPosixPath(const text& rel, truth& escapedRoot) -> text {
    when (rel.empty()) { escapedRoot = yes; give ""; }
    escapedRoot = no;
    give dirOf(rel);
}

// number of matching leading directory segments between two relative directories
func commonDirPrefixDepth(const text& dirA, const text& dirB) -> whole {
    when (dirA.empty() or dirB.empty()) give 0;
    listof<text> a = split(dirA, "/"), b = split(dirB, "/");
    whole k = 0;
    during (k < len(a) and k < len(b) and a[k] == b[k]) k++;
    give k;
}

func htmlEscape(const text& s) -> text {
    text out;
    out.reserve(s.size() + 8);
    for (letter c : s) {
        when (c == '&') out += "&amp;";
        elif (c == '<') out += "&lt;";
        elif (c == '>') out += "&gt;";
        elif (c == '"') out += "&quot;";
        otherwise out += c;
    }
    give out;
}

func jsonEscape(const text& s) -> text {
    text out;
    out.reserve(s.size() + 8);
    for (letter c : s) {
        when (c == '"') out += "\\\"";
        elif (c == '\\') out += "\\\\";
        elif (c == '\n') out += "\\n";
        elif (c == '\r') out += "\\r";
        elif (c == '\t') out += "\\t";
        elif ((unsigned char)c < 0x20) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", (unsigned char)c);
            out += buf;
        }
        otherwise out += c;
    }
    give out;
}

func nowString() -> text {
    time_t t = time(nullptr);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", localtime(&t));
    give text(buf);
}
