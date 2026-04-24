#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

typedef enum {
    // Literals
    TOK_INT_LIT,
    TOK_FLOAT_LIT,
    TOK_STRING_LIT,

    // Identifiers
    TOK_IDENT,

    // Keywords
    TOK_LET,
    TOK_FN,
    TOK_RETURN,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_FOR,
    TOK_IN,
    TOK_STRUCT,
    TOK_CAUSAL,
    TOK_WHY,
    TOK_CAUSE,
    TOK_TRACE,
    TOK_TRUE,
    TOK_FALSE,
    TOK_IMPORT,

    // Built-in types
    TOK_TYPE_INT,
    TOK_TYPE_FLOAT,
    TOK_TYPE_BOOL,
    TOK_TYPE_STRING,
    TOK_TYPE_VOID,

    // Arithmetic
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,

    // Comparison
    TOK_EQ,
    TOK_NEQ,
    TOK_LT,
    TOK_GT,
    TOK_LEQ,
    TOK_GEQ,

    // Logic
    TOK_AND,
    TOK_OR,
    TOK_NOT,

    // Assignment
    TOK_ASSIGN,
    TOK_PLUS_ASSIGN,
    TOK_MINUS_ASSIGN,

    // Punctuation
    TOK_ARROW,
    TOK_COLON,
    TOK_SEMICOLON,
    TOK_COMMA,
    TOK_DOT,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_LBRACKET,
    TOK_RBRACKET,

    TOK_EOF,
    TOK_INVALID,
} TokenType;

typedef struct {
    TokenType   type;
    char       *value;   // heap-allocated for TOK_IDENT, TOK_*_LIT; NULL otherwise
    int         line;
    int         col;
} Token;

typedef struct {
    const char *src;
    size_t      pos;
    int         line;
    int         col;
} Lexer;

Lexer       lexer_new(const char *src);
Token       lexer_next(Lexer *l);
Token       lexer_peek(Lexer *l);
const char *token_type_name(TokenType t);
void        token_free(Token *t);

#endif // LEXER_H
