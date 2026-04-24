#ifndef TYPECHECKER_H
#define TYPECHECKER_H

#include "ast.h"

typedef struct {
    int  had_error;
    char error_msg[512];
} TypeChecker;

TypeChecker typecheck_new(void);
void        typecheck_program(TypeChecker *tc, ASTNode *program);

#endif // TYPECHECKER_H
