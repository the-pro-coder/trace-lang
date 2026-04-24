#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include "ast.h"

typedef struct {
    Lexer   lexer;
    Token   current;
    Token   next;
    int     had_error;
    char    error_msg[512];
} Parser;

Parser   parser_new(const char *src);
ASTNode *parse_program(Parser *p);

#endif // PARSER_H
