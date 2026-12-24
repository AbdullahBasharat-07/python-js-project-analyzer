// lexer_js.h - PHASE 1 for JavaScript: LEXICAL ANALYSIS
// Splits JavaScript source text into tokens (same Token type as the Python lexer).
//   'N' name or keyword   'D' number   'S' string / template   'R' regex   'O' operator
// Comments are skipped. Names written inside ${...} of a template literal become
// 'N' tokens, so they count as uses of those names.
#pragma once
#include "common.h"
#include "lexer.h"

struct JsLex {
    listof<Token> toks;
    whole totalLines = 0;
    whole codeLines = 0;          // lines that hold at least one token
    listof<whole> docEndLines;    // lines where a /** ... */ comment ends (used to find documented functions)
};

// after these words a "/" starts a regular expression, not a division
func jsRegexMayFollow(const Token* prev) -> truth {
    when (prev == nullptr) give yes;
    when (prev->kind == 'D' or prev->kind == 'S' or prev->kind == 'R') give no;
    when (prev->kind == 'O') give !(prev->val == ")" or prev->val == "]" or prev->val == "}" or prev->val == "++" or prev->val == "--");
    static const unordered_set<text> kw = {"return", "typeof", "instanceof", "in", "of", "new", "delete", "void",
                                           "throw", "case", "do", "else", "yield", "await"};
    give kw.count(prev->val) > 0;
}

func isJsNameStart(letter c) -> truth { give isalpha((unsigned char)c) or c == '_' or c == '$' or (unsigned char)c >= 0x80; }
func isJsNameChar(letter c) -> truth { give isalnum((unsigned char)c) or c == '_' or c == '$' or (unsigned char)c >= 0x80; }

// names inside ${ ... } of a template literal
func addTemplateNames(const text& body, whole line, listof<Token>& out) -> nothing {
    size_t k = 0, n = body.size();
    during (k + 1 < n) {
        when (!(body[k] == '$' and body[k + 1] == '{')) { k++; skip; }
        k += 2;
        whole depth = 1;
        during (k < n and depth > 0) {
            letter c = body[k];
            when (c == '{') depth++;
            elif (c == '}') depth--;
            when (isJsNameStart(c)) {
                size_t j = k;
                during (j < n and isJsNameChar(body[j])) j++;
                out.push_back(Token{'N', body.substr(k, j - k), line});
                k = j;
                skip;
            }
            k++;
        }
    }
}

func lexJs(const text& raw) -> JsLex {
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

    JsLex res;
    size_t i = 0, n = src.size();
    whole line = 1;
    res.totalLines = (whole)std::count(src.begin(), src.end(), '\n') + ((n > 0 and src.back() != '\n') ? 1 : 0);

    static const char* ops4[] = {">>>="};
    static const char* ops3[] = {"...", "===", "!==", "**=", "<<=", ">>=", ">>>", "&&=", "||=", "?\?="};
    static const char* ops2[] = {"=>", "==", "!=", "<=", ">=", "&&", "||", "??", "?.", "++", "--", "+=", "-=", "*=", "/=",
                                 "%=", "&=", "|=", "^=", "<<", ">>", "**"};

    // a first line like "#!/usr/bin/env node" is not code
    when (n >= 2 and src[0] == '#' and src[1] == '!') during (i < n and src[i] != '\n') i++;

    during (i < n) {
        letter c = src[i];
        when (c == '\n') { line++; i++; skip; }
        when (c == ' ' or c == '\t' or c == '\f' or c == '\v') { i++; skip; }

        // comments
        when (c == '/' and i + 1 < n and src[i + 1] == '/') { during (i < n and src[i] != '\n') i++; skip; }
        when (c == '/' and i + 1 < n and src[i + 1] == '*') {
            truth isDoc = (i + 2 < n and src[i + 2] == '*');
            i += 2;
            during (i < n and !(src[i] == '*' and i + 1 < n and src[i + 1] == '/')) { when (src[i] == '\n') line++; i++; }
            i += 2;
            when (isDoc) res.docEndLines.push_back(line);
            skip;
        }

        // strings
        when (c == '"' or c == '\'') {
            whole startLine = line;
            size_t j = i + 1;
            text val;
            during (j < n and src[j] != c and src[j] != '\n') {
                when (src[j] == '\\' and j + 1 < n) {
                    when (src[j + 1] == '\n') line++;
                    elif (src[j + 1] == 'n') val += '\n';
                    elif (src[j + 1] == 't') val += '\t';
                    otherwise val += src[j + 1];
                    j += 2;
                    skip;
                }
                val += src[j++];
            }
            res.toks.push_back(Token{'S', val, startLine});
            i = (j < n and src[j] == c) ? j + 1 : j;
            skip;
        }

        // template literals: `text ${name} text`
        when (c == '`') {
            whole startLine = line;
            size_t j = i + 1;
            whole depth = 0;
            text body;
            during (j < n) {
                when (src[j] == '\\' and j + 1 < n) { when (src[j + 1] == '\n') line++; body += src[j]; body += src[j + 1]; j += 2; skip; }
                when (depth == 0 and src[j] == '`') stop;
                when (src[j] == '$' and j + 1 < n and src[j + 1] == '{') { depth++; body += "${"; j += 2; skip; }
                when (depth > 0 and src[j] == '{') depth++;
                elif (depth > 0 and src[j] == '}') depth--;
                when (src[j] == '\n') line++;
                body += src[j++];
            }
            // a template without ${} is a plain string (it may hold a file path)
            res.toks.push_back(Token{'S', contains(body, "${") ? text() : body, startLine});
            addTemplateNames(body, startLine, res.toks);
            i = j < n ? j + 1 : j;
            skip;
        }

        // names, keywords, #private names
        when (isJsNameStart(c) or (c == '#' and i + 1 < n and isJsNameStart(src[i + 1]))) {
            size_t j = i + 1;
            during (j < n and isJsNameChar(src[j])) j++;
            res.toks.push_back(Token{'N', src.substr(i, j - i), line});
            i = j;
            skip;
        }

        // numbers
        when (isdigit((unsigned char)c) or (c == '.' and i + 1 < n and isdigit((unsigned char)src[i + 1]))) {
            size_t j = i;
            during (j < n and (isalnum((unsigned char)src[j]) or src[j] == '.' or src[j] == '_')) j++;
            res.toks.push_back(Token{'D', src.substr(i, j - i), line});
            i = j;
            skip;
        }

        // regular expression literal
        when (c == '/' and jsRegexMayFollow(res.toks.empty() ? nullptr : &res.toks.back())) {
            size_t j = i + 1;
            truth inClass = no;
            during (j < n and src[j] != '\n' and (inClass or src[j] != '/')) {
                when (src[j] == '\\') j++;
                elif (src[j] == '[') inClass = yes;
                elif (src[j] == ']') inClass = no;
                j++;
            }
            when (j < n and src[j] == '/') {
                j++;
                during (j < n and isalpha((unsigned char)src[j])) j++;
                res.toks.push_back(Token{'R', src.substr(i, j - i), line});
                i = j;
                skip;
            }
        }

        // operators
        text op(1, c);
        for (auto o : ops4) when (src.compare(i, 4, o) == 0) { op = o; stop; }
        when (op.size() == 1) for (auto o : ops3) when (src.compare(i, 3, o) == 0) { op = o; stop; }
        when (op.size() == 1) for (auto o : ops2) when (src.compare(i, 2, o) == 0) { op = o; stop; }
        // "?." followed by a digit is a ternary (a ?.5 : 1), not optional chaining
        when (op == "?." and i + 2 < n and isdigit((unsigned char)src[i + 2])) op = "?";
        res.toks.push_back(Token{'O', op, line});
        i += op.size();
    }

    whole last = 0;
    for (const Token& t : res.toks) when (t.line != last) { res.codeLines++; last = t.line; }
    give res;
}
