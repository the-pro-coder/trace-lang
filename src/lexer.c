#include "lexer.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

static const struct { const char *kw; TokenType type; } KEYWORDS[] = {
    {"let",    TOK_LET},
    {"fn",     TOK_FN},
    {"return", TOK_RETURN},
    {"if",     TOK_IF},
    {"else",   TOK_ELSE},
    {"while",  TOK_WHILE},
    {"for",    TOK_FOR},
    {"in",     TOK_IN},
    {"struct", TOK_STRUCT},
    {"causal", TOK_CAUSAL},
    {"why",    TOK_WHY},
    {"cause",  TOK_CAUSE},
    {"trace",  TOK_TRACE},
    {"true",   TOK_TRUE},
    {"false",  TOK_FALSE},
    {"import", TOK_IMPORT},
    {"int",    TOK_TYPE_INT},
    {"float",  TOK_TYPE_FLOAT},
    {"bool",   TOK_TYPE_BOOL},
    {"string", TOK_TYPE_STRING},
    {"void",   TOK_TYPE_VOID},
    {NULL, 0}
};

Lexer lexer_new(const char *src) {
    return (Lexer){.src = src, .pos = 0, .line = 1, .col = 1};
}

static char lpeek(Lexer *l) { return l->src[l->pos]; }

static char lnext(Lexer *l) {
    char c = l->src[l->pos++];
    if (c == '\n') { l->line++; l->col = 1; }
    else l->col++;
    return c;
}

static void skip_ws_comments(Lexer *l) {
    for (;;) {
        while (isspace((unsigned char)lpeek(l))) lnext(l);
        if (lpeek(l) == '/' && l->src[l->pos + 1] == '/') {
            while (lpeek(l) && lpeek(l) != '\n') lnext(l);
        } else if (lpeek(l) == '/' && l->src[l->pos + 1] == '*') {
            lnext(l); lnext(l);
            while (lpeek(l) && !(lpeek(l) == '*' && l->src[l->pos + 1] == '/'))
                lnext(l);
            if (lpeek(l)) { lnext(l); lnext(l); }
        } else break;
    }
}

static char *xstrndup(const char *s, size_t n) {
    char *p = malloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

Token lexer_next(Lexer *l) {
    skip_ws_comments(l);
    int line = l->line, col = l->col;
    char c = lpeek(l);

    if (!c) return (Token){TOK_EOF, NULL, line, col};

    // String literal
    if (c == '"') {
        lnext(l);
        size_t start = l->pos;
        while (lpeek(l) && lpeek(l) != '"') {
            if (lpeek(l) == '\\') lnext(l);
            lnext(l);
        }
        char *val = xstrndup(l->src + start, l->pos - start);
        if (lpeek(l) == '"') lnext(l);
        return (Token){TOK_STRING_LIT, val, line, col};
    }

    // Number literal
    if (isdigit((unsigned char)c)) {
        size_t start = l->pos;
        int is_float = 0;
        while (isdigit((unsigned char)lpeek(l))) lnext(l);
        if (lpeek(l) == '.' && isdigit((unsigned char)l->src[l->pos + 1])) {
            is_float = 1;
            lnext(l);
            while (isdigit((unsigned char)lpeek(l))) lnext(l);
        }
        char *val = xstrndup(l->src + start, l->pos - start);
        return (Token){is_float ? TOK_FLOAT_LIT : TOK_INT_LIT, val, line, col};
    }

    // Identifier or keyword
    if (isalpha((unsigned char)c) || c == '_') {
        size_t start = l->pos;
        while (isalnum((unsigned char)lpeek(l)) || lpeek(l) == '_') lnext(l);
        char *val = xstrndup(l->src + start, l->pos - start);
        for (int i = 0; KEYWORDS[i].kw; i++) {
            if (strcmp(val, KEYWORDS[i].kw) == 0) {
                TokenType t = KEYWORDS[i].type;
                free(val);
                return (Token){t, NULL, line, col};
            }
        }
        return (Token){TOK_IDENT, val, line, col};
    }

    lnext(l);
    switch (c) {
        case '+':
            if (lpeek(l) == '=') { lnext(l); return (Token){TOK_PLUS_ASSIGN,  NULL, line, col}; }
            return (Token){TOK_PLUS, NULL, line, col};
        case '-':
            if (lpeek(l) == '>') { lnext(l); return (Token){TOK_ARROW,        NULL, line, col}; }
            if (lpeek(l) == '=') { lnext(l); return (Token){TOK_MINUS_ASSIGN, NULL, line, col}; }
            return (Token){TOK_MINUS, NULL, line, col};
        case '*': return (Token){TOK_STAR,      NULL, line, col};
        case '/': return (Token){TOK_SLASH,     NULL, line, col};
        case '%': return (Token){TOK_PERCENT,   NULL, line, col};
        case '=':
            if (lpeek(l) == '=') { lnext(l); return (Token){TOK_EQ,   NULL, line, col}; }
            return (Token){TOK_ASSIGN, NULL, line, col};
        case '!':
            if (lpeek(l) == '=') { lnext(l); return (Token){TOK_NEQ,  NULL, line, col}; }
            return (Token){TOK_NOT, NULL, line, col};
        case '<':
            if (lpeek(l) == '=') { lnext(l); return (Token){TOK_LEQ,  NULL, line, col}; }
            return (Token){TOK_LT, NULL, line, col};
        case '>':
            if (lpeek(l) == '=') { lnext(l); return (Token){TOK_GEQ,  NULL, line, col}; }
            return (Token){TOK_GT, NULL, line, col};
        case '&':
            if (lpeek(l) == '&') { lnext(l); return (Token){TOK_AND,  NULL, line, col}; }
            break;
        case '|':
            if (lpeek(l) == '|') { lnext(l); return (Token){TOK_OR,   NULL, line, col}; }
            break;
        case ':': return (Token){TOK_COLON,     NULL, line, col};
        case ';': return (Token){TOK_SEMICOLON, NULL, line, col};
        case ',': return (Token){TOK_COMMA,     NULL, line, col};
        case '.': return (Token){TOK_DOT,       NULL, line, col};
        case '(': return (Token){TOK_LPAREN,    NULL, line, col};
        case ')': return (Token){TOK_RPAREN,    NULL, line, col};
        case '{': return (Token){TOK_LBRACE,    NULL, line, col};
        case '}': return (Token){TOK_RBRACE,    NULL, line, col};
        case '[': return (Token){TOK_LBRACKET,  NULL, line, col};
        case ']': return (Token){TOK_RBRACKET,  NULL, line, col};
        default: break;
    }

    char *val = malloc(2);
    val[0] = c; val[1] = '\0';
    return (Token){TOK_INVALID, val, line, col};
}

Token lexer_peek(Lexer *l) {
    Lexer copy = *l;
    return lexer_next(&copy);
}

const char *token_type_name(TokenType t) {
    switch (t) {
        case TOK_INT_LIT:    return "INT_LIT";
        case TOK_FLOAT_LIT:  return "FLOAT_LIT";
        case TOK_STRING_LIT: return "STRING_LIT";
        case TOK_IDENT:      return "IDENT";
        case TOK_LET:        return "let";
        case TOK_FN:         return "fn";
        case TOK_RETURN:     return "return";
        case TOK_IF:         return "if";
        case TOK_ELSE:       return "else";
        case TOK_WHILE:      return "while";
        case TOK_FOR:        return "for";
        case TOK_IN:         return "in";
        case TOK_STRUCT:     return "struct";
        case TOK_CAUSAL:     return "causal";
        case TOK_WHY:        return "why";
        case TOK_CAUSE:      return "cause";
        case TOK_TRACE:      return "trace";
        case TOK_TRUE:       return "true";
        case TOK_FALSE:      return "false";
        case TOK_IMPORT:     return "import";
        case TOK_TYPE_INT:   return "int";
        case TOK_TYPE_FLOAT: return "float";
        case TOK_TYPE_BOOL:  return "bool";
        case TOK_TYPE_STRING:return "string";
        case TOK_TYPE_VOID:  return "void";
        case TOK_PLUS:       return "+";
        case TOK_MINUS:      return "-";
        case TOK_STAR:       return "*";
        case TOK_SLASH:      return "/";
        case TOK_PERCENT:    return "%";
        case TOK_EQ:         return "==";
        case TOK_NEQ:        return "!=";
        case TOK_LT:         return "<";
        case TOK_GT:         return ">";
        case TOK_LEQ:        return "<=";
        case TOK_GEQ:        return ">=";
        case TOK_AND:        return "&&";
        case TOK_OR:         return "||";
        case TOK_NOT:        return "!";
        case TOK_ASSIGN:     return "=";
        case TOK_ARROW:      return "->";
        case TOK_COLON:      return ":";
        case TOK_SEMICOLON:  return ";";
        case TOK_COMMA:      return ",";
        case TOK_DOT:        return ".";
        case TOK_LPAREN:     return "(";
        case TOK_RPAREN:     return ")";
        case TOK_LBRACE:     return "{";
        case TOK_RBRACE:     return "}";
        case TOK_LBRACKET:   return "[";
        case TOK_RBRACKET:   return "]";
        case TOK_EOF:        return "EOF";
        default:             return "INVALID";
    }
}

void token_free(Token *t) {
    if (t->value) { free(t->value); t->value = NULL; }
}
