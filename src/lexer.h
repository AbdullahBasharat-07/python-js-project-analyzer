// lexer.h - PHASE 1: LEXICAL ANALYSIS
// Splits Python source text into tokens, grouped into "logical lines"
// (a statement that may span several physical lines).
#pragma once
#include "common.h"

struct Token {
    letter kind;      // 'N' name, 'D' number, 'S' string, 'O' operator
    text   val;
    whole  line;
};

struct LogicalLine {
    whole indent  = 0;      // leading spaces (tab = next multiple of 8)
    whole line    = 0;      // first physical line
    whole endLine = 0;      // last physical line
    listof<Token> toks;
};

struct LexResult {
    listof<LogicalLine> lines;
    whole totalLines   = 0;
};

func isNameStart(letter c) -> truth {
    give isalpha((unsigned char)c) or c == '_' or (unsigned char)c >= 0x80;
}

func isNameChar(letter c) -> truth {
    give isalnum((unsigned char)c) or c == '_' or (unsigned char)c >= 0x80;
}

func isStringPrefix(const text& w) -> truth {
    for (letter c : w) {
        letter l = (letter)tolower((unsigned char)c);
        when (l != 'r' and l != 'b' and l != 'f' and l != 'u') give no;
    }
    give not w.empty();
}

// names used inside {...} of an f-string count as uses of those names
func addFStringNames(const text& body, whole line, LogicalLine& cur) -> nothing {
    size_t k = 0, n = body.size();
    during (k < n) {
        when (body[k] != '{') { k++; skip; }
        when (k + 1 < n and body[k + 1] == '{') { k += 2; skip; }
        k++;
        whole depth = 1;
        during (k < n and depth > 0) {
            letter c = body[k];
            when (c == '{') depth++;
            elif (c == '}') depth--;
            when (isdigit((unsigned char)c)) {
                during (k < n and isNameChar(body[k])) k++;
                skip;
            }
            when (isNameStart(c)) {
                size_t j = k;
                during (j < n and isNameChar(body[j])) j++;
                cur.toks.push_back(Token{'N', body.substr(k, j - k), line});
                k = j;
                skip;
            }
            k++;
        }
    }
}

func lexStringAt(const text& src, size_t& i, whole& line, LogicalLine& cur, const text& prefix) -> nothing {
    size_t n = src.size();
    letter q = src[i];
    truth triple = (i + 2 < n and src[i + 1] == q and src[i + 2] == q);
    whole startLine = line;
    truth isF = contains(prefix, "f") or contains(prefix, "F");
    truth isRaw = contains(prefix, "r") or contains(prefix, "R");
    i += triple ? 3 : 1;
    size_t bodyStart = i, bodyEnd = n;
    during (i < n) {
        letter d = src[i];
        when (d == '\\') {
            when (i + 1 < n and src[i + 1] == '\n') line++;
            i += 2;
            skip;
        }
        when (triple) {
            when (d == q and i + 2 < n and src[i + 1] == q and src[i + 2] == q) {
                bodyEnd = i; i += 3; stop;
            }
            when (d == '\n') line++;
            i++;
        } otherwise {
            when (d == q) { bodyEnd = i; i++; stop; }
            when (d == '\n') { bodyEnd = i; stop; }     // unterminated string
            i++;
        }
    }
    when (i >= n and bodyEnd == n) bodyEnd = n;
    // keep short string literal text for path / sys.path / non-Python file detection
    text val;
    when (bodyEnd > bodyStart and bodyEnd - bodyStart <= 4096) {
        text rawBody = src.substr(bodyStart, bodyEnd - bodyStart);
        when (isRaw) val = rawBody;
        otherwise {
            val.reserve(rawBody.size());
            for (size_t k = 0; k < rawBody.size(); k++) {
                when (rawBody[k] == '\\' and k + 1 < rawBody.size()) {
                    letter nxt = rawBody[k + 1];
                    when (nxt == '\\' or nxt == '\'' or nxt == '"') { val += nxt; k++; skip; }
                    elif (nxt == 'n') { val += '\n'; k++; skip; }
                    elif (nxt == 't') { val += '\t'; k++; skip; }
                    elif (nxt == 'r') { val += '\r'; k++; skip; }
                    elif (nxt == '\n') { k++; skip; }
                }
                val += rawBody[k];
            }
        }
    }
    cur.toks.push_back(Token{'S', val, startLine});
    when (isF and bodyEnd > bodyStart) addFStringNames(src.substr(bodyStart, bodyEnd - bodyStart), startLine, cur);
}

func lexPython(const text& raw) -> LexResult {
    // normalise line endings and drop a UTF-8 byte order mark
    text src;
    src.reserve(raw.size());
    for (size_t k = 0; k < raw.size(); k++) {
        when (raw[k] == '\r') {
            when (!(k + 1 < raw.size() and raw[k + 1] == '\n')) src += '\n';
            skip;
        }
        src += raw[k];
    }
    when (src.size() >= 3 and (unsigned char)src[0] == 0xEF and (unsigned char)src[1] == 0xBB and (unsigned char)src[2] == 0xBF) src.erase(0, 3);

    LexResult res;
    size_t i = 0, n = src.size();
    whole line = 1, depth = 0;
    truth atStart = yes;
    LogicalLine cur;
    res.totalLines = (whole)std::count(src.begin(), src.end(), '\n') + ((n > 0 and src.back() != '\n') ? 1 : 0);

    static const char* ops3[] = {"...", "**=", "//=", ">>=", "<<="};
    static const char* ops2[] = {"->", "**", "//", ":=", "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>", "@="};

    during (i < n) {
        when (atStart and depth == 0) {
            whole col = 0;
            during (i < n and (src[i] == ' ' or src[i] == '\t' or src[i] == '\f')) {
                when (src[i] == ' ') col++;
                elif (src[i] == '\t') col = (col / 8 + 1) * 8;
                i++;
            }
            when (i >= n) stop;
            when (src[i] == '\n') { line++; i++; skip; }
            when (src[i] == '#') {
                during (i < n and src[i] != '\n') i++;
                when (i < n) { i++; line++; }
                skip;
            }
            cur = LogicalLine();
            cur.indent = col;
            cur.line = line;
            atStart = no;
        }

        letter c = src[i];
        when (c == ' ' or c == '\t' or c == '\f') { i++; skip; }
        when (c == '\\' and i + 1 < n and src[i + 1] == '\n') { i += 2; line++; skip; }
        when (c == '\n') {
            when (depth > 0) { line++; i++; skip; }
            cur.endLine = line;
            when (!cur.toks.empty()) res.lines.push_back(cur);
            atStart = yes;
            line++;
            i++;
            skip;
        }
        when (c == '#') { during (i < n and src[i] != '\n') i++; skip; }

        when (c == '"' or c == '\'') { lexStringAt(src, i, line, cur, ""); skip; }

        when (isNameStart(c)) {
            size_t j = i;
            during (j < n and isNameChar(src[j])) j++;
            text word = src.substr(i, j - i);
            when (j < n and (src[j] == '"' or src[j] == '\'') and word.size() <= 2 and isStringPrefix(word)) {
                i = j;
                lexStringAt(src, i, line, cur, word);
                skip;
            }
            cur.toks.push_back(Token{'N', word, line});
            i = j;
            skip;
        }

        when (isdigit((unsigned char)c) or (c == '.' and i + 1 < n and isdigit((unsigned char)src[i + 1]))) {
            size_t j = i;
            during (j < n and (isalnum((unsigned char)src[j]) or src[j] == '.' or src[j] == '_')) j++;
            cur.toks.push_back(Token{'D', src.substr(i, j - i), line});
            i = j;
            skip;
        }

        when (c == '(' or c == '[' or c == '{') depth++;
        elif (c == ')' or c == ']' or c == '}') { when (depth > 0) depth--; }

        text op(1, c);
        for (auto o : ops3) when (src.compare(i, 3, o) == 0) { op = o; stop; }
        when (op.size() == 1) {
            for (auto o : ops2) when (src.compare(i, 2, o) == 0) { op = o; stop; }
        }
        cur.toks.push_back(Token{'O', op, line});
        i += op.size();
    }
    // last statement without a final newline
    when (!cur.toks.empty() and (res.lines.empty() or res.lines.back().line != cur.line)) {
        cur.endLine = line;
        res.lines.push_back(cur);
    }
    give res;
}
