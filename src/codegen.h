#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"
#include <stdio.h>

typedef struct {
    FILE   *out;           // LLVM IR output file
    int     tmp_counter;   // SSA register counter (monotonic across functions)
    int     str_counter;   // global string/cause constant counter
    int     lbl_counter;   // label counter
    int     had_error;
    char    error_msg[256];
    // Local variable map (name → alloca register, is_causal flag)
    struct LocalVar {
        char name[64];
        char reg[64];
        int  is_causal;
    } locals[256];
    int  local_count;
    char current_fn[64];
} CodeGen;

CodeGen codegen_new(FILE *out);
void    codegen_program(CodeGen *cg, ASTNode *program);

#endif // CODEGEN_H
