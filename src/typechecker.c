#include "typechecker.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// ── Symbol table (simple linked-list scope chain) ────────────────────────────

typedef struct Sym {
    char     *name;
    TypeInfo *type;
    struct Sym *next;
} Sym;

typedef struct Scope {
    Sym         *syms;
    struct Scope *parent;
} Scope;

static Scope *scope_push(Scope *parent) {
    Scope *s = calloc(1, sizeof(Scope));
    s->parent = parent;
    return s;
}

static void scope_pop(Scope **sp) {
    Scope *s = *sp;
    Sym *sym  = s->syms;
    while (sym) { Sym *n = sym->next; free(sym->name); free(sym); sym = n; }
    *sp = s->parent;
    free(s);
}

static void scope_define(Scope *s, const char *name, TypeInfo *type) {
    Sym *sym  = calloc(1, sizeof(Sym));
    sym->name = strdup(name);
    sym->type = type;
    sym->next = s->syms;
    s->syms   = sym;
}

static TypeInfo *scope_lookup(Scope *s, const char *name) {
    for (; s; s = s->parent)
        for (Sym *sym = s->syms; sym; sym = sym->next)
            if (strcmp(sym->name, name) == 0) return sym->type;
    return NULL;
}

// ── Internal context ─────────────────────────────────────────────────────────

typedef struct {
    TypeChecker *tc;
    Scope       *scope;
    TypeInfo    *current_fn_ret;  // expected return type of current fn
} Ctx;

static void tc_error(Ctx *c, int line, int col, const char *msg) {
    if (c->tc->had_error) return;
    c->tc->had_error = 1;
    snprintf(c->tc->error_msg, sizeof(c->tc->error_msg),
             "[trc] type error at %d:%d — %s", line, col, msg);
    fprintf(stderr, "%s\n", c->tc->error_msg);
}

// ── Type helpers ─────────────────────────────────────────────────────────────

static TypeInfo *unwrap_causal(TypeInfo *t) {
    return (t && t->kind == TYPE_CAUSAL) ? t->inner : t;
}

static TypeInfo *copy_type(const TypeInfo *t) {
    if (!t) return NULL;
    TypeInfo *c = type_new(t->kind);
    if (t->name)  c->name  = strdup(t->name);
    if (t->inner) c->inner = copy_type(t->inner);
    return c;
}

// ── Expression type inference ─────────────────────────────────────────────────

static TypeInfo *infer_expr(Ctx *c, ASTNode *n);

static TypeInfo *infer_binop(Ctx *c, ASTNode *n) {
    TypeInfo *l = unwrap_causal(infer_expr(c, n->binop.left));
    TypeInfo *r = unwrap_causal(infer_expr(c, n->binop.right));

    switch (n->binop.op) {
        case BINOP_ADD: case BINOP_SUB: case BINOP_MUL:
        case BINOP_DIV: case BINOP_MOD:
            if (!type_equals(l, r)) {
                char msg[128];
                char *ls = type_to_str(l), *rs = type_to_str(r);
                snprintf(msg, sizeof(msg), "type mismatch: '%s' vs '%s'", ls, rs);
                free(ls); free(rs);
                tc_error(c, n->line, n->col, msg);
            }
            return copy_type(l);
        case BINOP_EQ: case BINOP_NEQ: case BINOP_LT:
        case BINOP_GT: case BINOP_LEQ: case BINOP_GEQ:
        case BINOP_AND: case BINOP_OR:
            return type_new(TYPE_BOOL);
    }
    return type_new(TYPE_UNKNOWN);
}

static TypeInfo *infer_expr(Ctx *c, ASTNode *n) {
    if (!n) return type_new(TYPE_VOID);
    TypeInfo *t = NULL;

    switch (n->kind) {
        case NODE_INT_LIT:    t = type_new(TYPE_INT);    break;
        case NODE_FLOAT_LIT:  t = type_new(TYPE_FLOAT);  break;
        case NODE_STRING_LIT: t = type_new(TYPE_STRING); break;
        case NODE_BOOL_LIT:   t = type_new(TYPE_BOOL);   break;

        case NODE_IDENT: {
            TypeInfo *found = scope_lookup(c->scope, n->str_val);
            if (!found) {
                char msg[128];
                snprintf(msg, sizeof(msg), "undefined variable '%s'", n->str_val);
                tc_error(c, n->line, n->col, msg);
                t = type_new(TYPE_UNKNOWN);
            } else {
                t = copy_type(found);
            }
            break;
        }

        case NODE_BINOP: t = infer_binop(c, n); break;

        case NODE_UNOP: {
            TypeInfo *inner = unwrap_causal(infer_expr(c, n->unop.operand));
            t = (n->unop.op == UNOP_NOT)
                ? type_new(TYPE_BOOL)
                : copy_type(inner);
            break;
        }

        case NODE_ASSIGN: {
            TypeInfo *vt  = unwrap_causal(infer_expr(c, n->assign.value));
            infer_expr(c, n->assign.target);
            t = copy_type(vt);
            break;
        }

        case NODE_CALL: {
            TypeInfo *callee = scope_lookup(c->scope,
                n->call.callee->kind == NODE_IDENT ? n->call.callee->str_val : "");
            // For now, trust the declared return type
            t = callee ? copy_type(callee) : type_new(TYPE_UNKNOWN);
            for (size_t i = 0; i < n->call.arg_count; i++)
                infer_expr(c, n->call.args[i]);
            break;
        }

        case NODE_FIELD_ACCESS:
            infer_expr(c, n->field.object);
            t = type_new(TYPE_UNKNOWN);  // resolved later with struct info
            break;

        case NODE_INDEX:
            infer_expr(c, n->index.object);
            infer_expr(c, n->index.index);
            t = type_new(TYPE_UNKNOWN);
            break;

        case NODE_CAUSE_EXPR: {
            // Propagates the type of its body's last statement
            // For simplicity, treat as void — the block is executed for side effects
            t = type_new(TYPE_VOID);
            break;
        }

        case NODE_TRACE_EXPR:
            t = copy_type(infer_expr(c, n->trace.expr));
            break;

        case NODE_WHY_EXPR:
            infer_expr(c, n->why.subject);
            if (n->why.comparand) infer_expr(c, n->why.comparand);
            t = type_new(TYPE_STRING);  // why returns a string description
            break;

        default:
            t = type_new(TYPE_UNKNOWN);
            break;
    }

    n->resolved_type = t;
    return t;
}

// ── Statement checking ────────────────────────────────────────────────────────

static void check_stmt(Ctx *c, ASTNode *n);

static void check_block(Ctx *c, ASTNode *n) {
    Scope *saved = c->scope;
    c->scope     = scope_push(saved);
    for (size_t i = 0; i < n->block.count; i++)
        check_stmt(c, n->block.stmts[i]);
    scope_pop(&c->scope);
    c->scope = saved;
}

static void check_stmt(Ctx *c, ASTNode *n) {
    if (!n) return;
    switch (n->kind) {
        case NODE_LET: {
            TypeInfo *declared = n->let.type;
            if (n->let.init) {
                TypeInfo *actual = unwrap_causal(infer_expr(c, n->let.init));
                TypeInfo *decl_inner = unwrap_causal(declared);
                if (!type_equals(actual, decl_inner) &&
                    decl_inner->kind != TYPE_UNKNOWN &&
                    actual->kind     != TYPE_UNKNOWN) {
                    char msg[256];
                    char *ds = type_to_str(decl_inner), *as = type_to_str(actual);
                    snprintf(msg, sizeof(msg),
                             "cannot assign '%s' to '%s %s'", as,
                             n->let.is_causal ? "causal" : "", ds);
                    free(ds); free(as);
                    tc_error(c, n->line, n->col, msg);
                }
            }
            scope_define(c->scope, n->let.name, copy_type(declared));
            n->resolved_type = copy_type(declared);
            break;
        }

        case NODE_RETURN: {
            TypeInfo *actual = n->ret.value
                ? unwrap_causal(infer_expr(c, n->ret.value))
                : type_new(TYPE_VOID);
            TypeInfo *expected = unwrap_causal(c->current_fn_ret);
            if (!type_equals(actual, expected)) {
                char msg[256];
                char *as = type_to_str(actual), *es = type_to_str(expected);
                snprintf(msg, sizeof(msg),
                         "return type mismatch: expected '%s', got '%s'", es, as);
                free(as); free(es);
                tc_error(c, n->line, n->col, msg);
            }
            break;
        }

        case NODE_IF: {
            TypeInfo *ct = unwrap_causal(infer_expr(c, n->if_.cond));
            if (ct->kind != TYPE_BOOL) {
                char *cs = type_to_str(ct);
                char msg[128];
                snprintf(msg, sizeof(msg),
                         "if condition must be bool, got '%s'", cs);
                free(cs);
                tc_error(c, n->line, n->col, msg);
            }
            check_block(c, n->if_.then);
            if (n->if_.else_) {
                if (n->if_.else_->kind == NODE_BLOCK)
                    check_block(c, n->if_.else_);
                else
                    check_stmt(c, n->if_.else_);
            }
            break;
        }

        case NODE_WHILE: {
            TypeInfo *ct = unwrap_causal(infer_expr(c, n->while_.cond));
            if (ct->kind != TYPE_BOOL) {
                char *cs = type_to_str(ct);
                char msg[128];
                snprintf(msg, sizeof(msg),
                         "while condition must be bool, got '%s'", cs);
                free(cs);
                tc_error(c, n->line, n->col, msg);
            }
            check_block(c, n->while_.body);
            break;
        }

        case NODE_FOR:
            infer_expr(c, n->for_.iter);
            c->scope = scope_push(c->scope);
            scope_define(c->scope, n->for_.var, type_new(TYPE_INT));
            check_block(c, n->for_.body);
            scope_pop(&c->scope);
            break;

        case NODE_BLOCK:
            check_block(c, n);
            break;

        case NODE_EXPR_STMT:
            infer_expr(c, n->expr_stmt.expr);
            break;

        case NODE_WHY_STMT:
            infer_expr(c, n->why_stmt.subject);
            if (n->why_stmt.comparand) infer_expr(c, n->why_stmt.comparand);
            break;

        default: break;
    }
}

// ── Top-level declaration checking ───────────────────────────────────────────

static void check_decl(Ctx *c, ASTNode *n) {
    switch (n->kind) {
        case NODE_FN_DECL: {
            // Register the function in the outer scope with its return type
            scope_define(c->scope, n->fn.name, copy_type(n->fn.ret_type));

            TypeInfo *saved_ret = c->current_fn_ret;
            c->current_fn_ret   = n->fn.ret_type;
            c->scope = scope_push(c->scope);
            for (size_t i = 0; i < n->fn.param_count; i++)
                scope_define(c->scope, n->fn.params[i].name,
                             copy_type(n->fn.params[i].type));
            check_block(c, n->fn.body);
            scope_pop(&c->scope);
            c->current_fn_ret = saved_ret;
            break;
        }

        case NODE_STRUCT_DECL:
            // Register struct as a known type name — full field resolution
            // would require a separate pass; skipped here for brevity.
            scope_define(c->scope, n->struct_.name,
                         type_struct(n->struct_.name));
            break;

        case NODE_IMPORT:
            // Import resolution skipped in this pass.
            break;

        default:
            check_stmt(c, n);
            break;
    }
}

// ── Public API ────────────────────────────────────────────────────────────────

TypeChecker typecheck_new(void) {
    return (TypeChecker){0};
}

void typecheck_program(TypeChecker *tc, ASTNode *program) {
    Ctx c = {0};
    c.tc    = tc;
    c.scope = scope_push(NULL);

    // Pre-declare built-ins
    scope_define(c.scope, "print",   type_new(TYPE_VOID));
    scope_define(c.scope, "println", type_new(TYPE_VOID));
    scope_define(c.scope, "read",    type_new(TYPE_STRING));
    scope_define(c.scope, "len",     type_new(TYPE_INT));
    scope_define(c.scope, "str",     type_new(TYPE_STRING));
    scope_define(c.scope, "int",     type_new(TYPE_INT));
    scope_define(c.scope, "float",   type_new(TYPE_FLOAT));

    for (size_t i = 0; i < program->program.count; i++)
        check_decl(&c, program->program.decls[i]);

    scope_pop(&c.scope);
}
