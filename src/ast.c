#include "ast.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// ── Type helpers ──────────────────────────────────────────────────────────────

TypeInfo *type_new(TypeKind kind) {
    TypeInfo *t = calloc(1, sizeof(TypeInfo));
    t->kind = kind;
    return t;
}

TypeInfo *type_causal(TypeInfo *inner) {
    TypeInfo *t = type_new(TYPE_CAUSAL);
    t->inner = inner;
    return t;
}

TypeInfo *type_struct(const char *name) {
    TypeInfo *t = type_new(TYPE_STRUCT);
    t->name = strdup(name);
    return t;
}

void type_free(TypeInfo *t) {
    if (!t) return;
    if (t->name)  free(t->name);
    if (t->inner) type_free(t->inner);
    free(t);
}

int type_equals(const TypeInfo *a, const TypeInfo *b) {
    if (!a || !b) return a == b;
    if (a->kind != b->kind) return 0;
    if (a->kind == TYPE_STRUCT)
        return strcmp(a->name, b->name) == 0;
    if (a->kind == TYPE_CAUSAL)
        return type_equals(a->inner, b->inner);
    return 1;
}

char *type_to_str(const TypeInfo *t) {
    if (!t) return strdup("null");
    switch (t->kind) {
        case TYPE_INT:    return strdup("int");
        case TYPE_FLOAT:  return strdup("float");
        case TYPE_BOOL:   return strdup("bool");
        case TYPE_STRING: return strdup("string");
        case TYPE_VOID:   return strdup("void");
        case TYPE_UNKNOWN:return strdup("unknown");
        case TYPE_STRUCT: {
            char *buf = malloc(strlen(t->name) + 1);
            strcpy(buf, t->name);
            return buf;
        }
        case TYPE_CAUSAL: {
            char *inner = type_to_str(t->inner);
            size_t len  = strlen("causal ") + strlen(inner) + 1;
            char  *buf  = malloc(len);
            snprintf(buf, len, "causal %s", inner);
            free(inner);
            return buf;
        }
    }
    return strdup("unknown");
}

// ── Node helpers ──────────────────────────────────────────────────────────────

ASTNode *node_new(NodeKind kind, int line, int col) {
    ASTNode *n = calloc(1, sizeof(ASTNode));
    n->kind = kind;
    n->line = line;
    n->col  = col;
    return n;
}

static void free_children(ASTNode *n) {
    if (!n) return;
    switch (n->kind) {
        case NODE_STRING_LIT: free(n->str_val); break;
        case NODE_IDENT:      free(n->str_val); break;
        case NODE_BINOP:
            node_free(n->binop.left);
            node_free(n->binop.right);
            break;
        case NODE_UNOP:
            node_free(n->unop.operand);
            break;
        case NODE_CALL:
            node_free(n->call.callee);
            for (size_t i = 0; i < n->call.arg_count; i++)
                node_free(n->call.args[i]);
            free(n->call.args);
            break;
        case NODE_FIELD_ACCESS:
            node_free(n->field.object);
            free(n->field.field);
            break;
        case NODE_INDEX:
            node_free(n->index.object);
            node_free(n->index.index);
            break;
        case NODE_ASSIGN:
            node_free(n->assign.target);
            node_free(n->assign.value);
            break;
        case NODE_CAUSE_EXPR:
            free(n->cause_expr.label);
            node_free(n->cause_expr.body);
            break;
        case NODE_TRACE_EXPR:
            node_free(n->trace.expr);
            break;
        case NODE_WHY_EXPR:
            node_free(n->why.subject);
            node_free(n->why.comparand);
            break;
        case NODE_LET:
            free(n->let.name);
            type_free(n->let.type);
            node_free(n->let.init);
            break;
        case NODE_RETURN:
            node_free(n->ret.value);
            break;
        case NODE_IF:
            node_free(n->if_.cond);
            node_free(n->if_.then);
            node_free(n->if_.else_);
            break;
        case NODE_WHILE:
            node_free(n->while_.cond);
            node_free(n->while_.body);
            break;
        case NODE_FOR:
            free(n->for_.var);
            node_free(n->for_.iter);
            node_free(n->for_.body);
            break;
        case NODE_BLOCK:
            for (size_t i = 0; i < n->block.count; i++)
                node_free(n->block.stmts[i]);
            free(n->block.stmts);
            break;
        case NODE_EXPR_STMT:
            node_free(n->expr_stmt.expr);
            break;
        case NODE_WHY_STMT:
            node_free(n->why_stmt.subject);
            node_free(n->why_stmt.comparand);
            break;
        case NODE_FN_DECL:
            free(n->fn.name);
            for (size_t i = 0; i < n->fn.param_count; i++) {
                free(n->fn.params[i].name);
                type_free(n->fn.params[i].type);
            }
            free(n->fn.params);
            type_free(n->fn.ret_type);
            node_free(n->fn.body);
            break;
        case NODE_STRUCT_DECL:
            free(n->struct_.name);
            for (size_t i = 0; i < n->struct_.field_count; i++) {
                free(n->struct_.fields[i].name);
                type_free(n->struct_.fields[i].type);
            }
            free(n->struct_.fields);
            break;
        case NODE_IMPORT:
            free(n->import.path);
            break;
        case NODE_PROGRAM:
            for (size_t i = 0; i < n->program.count; i++)
                node_free(n->program.decls[i]);
            free(n->program.decls);
            break;
        default: break;
    }
    type_free(n->resolved_type);
}

void node_free(ASTNode *n) {
    if (!n) return;
    free_children(n);
    free(n);
}
