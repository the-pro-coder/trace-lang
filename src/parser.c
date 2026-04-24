#include "parser.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// ── Internal helpers ─────────────────────────────────────────────────────────

static void advance(Parser *p) {
    token_free(&p->current);
    p->current = p->next;
    p->next    = lexer_next(&p->lexer);
}

static Token cur(Parser *p)  { return p->current; }
static Token peek(Parser *p) { return p->next; }

static int check(Parser *p, TokenType t) { return p->current.type == t; }

static int match(Parser *p, TokenType t) {
    if (check(p, t)) { advance(p); return 1; }
    return 0;
}

static void error_at(Parser *p, int line, int col, const char *msg) {
    if (p->had_error) return;
    p->had_error = 1;
    snprintf(p->error_msg, sizeof(p->error_msg),
             "[trc] error at %d:%d — %s", line, col, msg);
    fprintf(stderr, "%s\n", p->error_msg);
}

static void expect(Parser *p, TokenType t) {
    if (check(p, t)) { advance(p); return; }
    char msg[256];
    snprintf(msg, sizeof(msg), "expected '%s', got '%s'",
             token_type_name(t), token_type_name(cur(p).type));
    error_at(p, cur(p).line, cur(p).col, msg);
}

// ── Type parser ───────────────────────────────────────────────────────────────

static TypeInfo *parse_type(Parser *p) {
    if (check(p, TOK_CAUSAL)) {
        advance(p);
        TypeInfo *inner = parse_type(p);
        return type_causal(inner);
    }
    if (check(p, TOK_TYPE_INT))    { advance(p); return type_new(TYPE_INT);    }
    if (check(p, TOK_TYPE_FLOAT))  { advance(p); return type_new(TYPE_FLOAT);  }
    if (check(p, TOK_TYPE_BOOL))   { advance(p); return type_new(TYPE_BOOL);   }
    if (check(p, TOK_TYPE_STRING)) { advance(p); return type_new(TYPE_STRING); }
    if (check(p, TOK_TYPE_VOID))   { advance(p); return type_new(TYPE_VOID);   }
    if (check(p, TOK_IDENT)) {
        char *name = strdup(cur(p).value);
        advance(p);
        return type_struct(name);
    }
    error_at(p, cur(p).line, cur(p).col, "expected type");
    return type_new(TYPE_UNKNOWN);
}

// ── Forward declarations ─────────────────────────────────────────────────────

static ASTNode *parse_expr(Parser *p);
static ASTNode *parse_stmt(Parser *p);
static ASTNode *parse_block(Parser *p);
static ASTNode *parse_decl(Parser *p);

// ── Expression parsing (recursive descent / Pratt-style) ─────────────────────

static ASTNode *parse_primary(Parser *p) {
    int line = cur(p).line, col = cur(p).col;

    if (check(p, TOK_INT_LIT)) {
        ASTNode *n = node_new(NODE_INT_LIT, line, col);
        n->int_val = atoll(cur(p).value);
        advance(p);
        return n;
    }
    if (check(p, TOK_FLOAT_LIT)) {
        ASTNode *n = node_new(NODE_FLOAT_LIT, line, col);
        n->float_val = atof(cur(p).value);
        advance(p);
        return n;
    }
    if (check(p, TOK_STRING_LIT)) {
        ASTNode *n = node_new(NODE_STRING_LIT, line, col);
        n->str_val = strdup(cur(p).value);
        advance(p);
        return n;
    }
    if (check(p, TOK_TRUE)) {
        ASTNode *n = node_new(NODE_BOOL_LIT, line, col);
        n->bool_val = 1; advance(p); return n;
    }
    if (check(p, TOK_FALSE)) {
        ASTNode *n = node_new(NODE_BOOL_LIT, line, col);
        n->bool_val = 0; advance(p); return n;
    }
    if (check(p, TOK_IDENT)) {
        ASTNode *n = node_new(NODE_IDENT, line, col);
        n->str_val = strdup(cur(p).value);
        advance(p);
        return n;
    }
    if (check(p, TOK_LPAREN)) {
        advance(p);
        ASTNode *inner = parse_expr(p);
        expect(p, TOK_RPAREN);
        return inner;
    }
    // cause "label" { block }
    if (check(p, TOK_CAUSE)) {
        advance(p);
        ASTNode *n = node_new(NODE_CAUSE_EXPR, line, col);
        if (!check(p, TOK_STRING_LIT)) {
            error_at(p, cur(p).line, cur(p).col, "expected string label after 'cause'");
            n->cause_expr.label = strdup("");
        } else {
            n->cause_expr.label = strdup(cur(p).value);
            advance(p);
        }
        n->cause_expr.body = parse_block(p);
        return n;
    }
    // trace <expr>
    if (check(p, TOK_TRACE)) {
        advance(p);
        ASTNode *n = node_new(NODE_TRACE_EXPR, line, col);
        n->trace.expr = parse_expr(p);
        return n;
    }
    // why <expr>  (expression form)
    if (check(p, TOK_WHY)) {
        advance(p);
        ASTNode *n = node_new(NODE_WHY_EXPR, line, col);
        n->why.subject   = parse_expr(p);
        n->why.comparand = NULL;
        if (check(p, TOK_EQ) || check(p, TOK_NEQ) ||
            check(p, TOK_LT) || check(p, TOK_GT)  ||
            check(p, TOK_LEQ)|| check(p, TOK_GEQ)) {
            advance(p);
            n->why.comparand = parse_expr(p);
        }
        return n;
    }

    char msg[128];
    snprintf(msg, sizeof(msg), "unexpected token '%s' in expression",
             token_type_name(cur(p).type));
    error_at(p, line, col, msg);
    advance(p);
    return node_new(NODE_INT_LIT, line, col);
}

static ASTNode *parse_postfix(Parser *p) {
    ASTNode *n = parse_primary(p);
    for (;;) {
        int line = cur(p).line, col = cur(p).col;
        if (check(p, TOK_DOT)) {
            advance(p);
            if (!check(p, TOK_IDENT)) {
                error_at(p, cur(p).line, cur(p).col, "expected field name after '.'");
                break;
            }
            ASTNode *acc = node_new(NODE_FIELD_ACCESS, line, col);
            acc->field.object = n;
            acc->field.field  = strdup(cur(p).value);
            advance(p);
            n = acc;
        } else if (check(p, TOK_LPAREN)) {
            advance(p);
            ASTNode *call = node_new(NODE_CALL, line, col);
            call->call.callee    = n;
            call->call.args      = NULL;
            call->call.arg_count = 0;
            while (!check(p, TOK_RPAREN) && !check(p, TOK_EOF)) {
                call->call.args = realloc(call->call.args,
                    (call->call.arg_count + 1) * sizeof(ASTNode *));
                call->call.args[call->call.arg_count++] = parse_expr(p);
                if (!match(p, TOK_COMMA)) break;
            }
            expect(p, TOK_RPAREN);
            n = call;
        } else if (check(p, TOK_LBRACKET)) {
            advance(p);
            ASTNode *idx = node_new(NODE_INDEX, line, col);
            idx->index.object = n;
            idx->index.index  = parse_expr(p);
            expect(p, TOK_RBRACKET);
            n = idx;
        } else break;
    }
    return n;
}

static ASTNode *parse_unary(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    if (check(p, TOK_NOT)) {
        advance(p);
        ASTNode *n = node_new(NODE_UNOP, line, col);
        n->unop.op      = UNOP_NOT;
        n->unop.operand = parse_unary(p);
        return n;
    }
    if (check(p, TOK_MINUS)) {
        advance(p);
        ASTNode *n = node_new(NODE_UNOP, line, col);
        n->unop.op      = UNOP_NEG;
        n->unop.operand = parse_unary(p);
        return n;
    }
    return parse_postfix(p);
}

static ASTNode *parse_mul(Parser *p) {
    ASTNode *left = parse_unary(p);
    while (check(p, TOK_STAR) || check(p, TOK_SLASH) || check(p, TOK_PERCENT)) {
        int line = cur(p).line, col = cur(p).col;
        BinOpKind op;
        if      (check(p, TOK_STAR))    op = BINOP_MUL;
        else if (check(p, TOK_SLASH))   op = BINOP_DIV;
        else                            op = BINOP_MOD;
        advance(p);
        ASTNode *n   = node_new(NODE_BINOP, line, col);
        n->binop.op  = op;
        n->binop.left  = left;
        n->binop.right = parse_unary(p);
        left = n;
    }
    return left;
}

static ASTNode *parse_add(Parser *p) {
    ASTNode *left = parse_mul(p);
    while (check(p, TOK_PLUS) || check(p, TOK_MINUS)) {
        int line = cur(p).line, col = cur(p).col;
        BinOpKind op = check(p, TOK_PLUS) ? BINOP_ADD : BINOP_SUB;
        advance(p);
        ASTNode *n    = node_new(NODE_BINOP, line, col);
        n->binop.op   = op;
        n->binop.left  = left;
        n->binop.right = parse_mul(p);
        left = n;
    }
    return left;
}

static ASTNode *parse_relational(Parser *p) {
    ASTNode *left = parse_add(p);
    while (check(p,TOK_LT)||check(p,TOK_GT)||check(p,TOK_LEQ)||check(p,TOK_GEQ)) {
        int line = cur(p).line, col = cur(p).col;
        BinOpKind op;
        if      (check(p, TOK_LT))  op = BINOP_LT;
        else if (check(p, TOK_GT))  op = BINOP_GT;
        else if (check(p, TOK_LEQ)) op = BINOP_LEQ;
        else                        op = BINOP_GEQ;
        advance(p);
        ASTNode *n     = node_new(NODE_BINOP, line, col);
        n->binop.op    = op;
        n->binop.left  = left;
        n->binop.right = parse_add(p);
        left = n;
    }
    return left;
}

static ASTNode *parse_equality(Parser *p) {
    ASTNode *left = parse_relational(p);
    while (check(p, TOK_EQ) || check(p, TOK_NEQ)) {
        int line = cur(p).line, col = cur(p).col;
        BinOpKind op = check(p, TOK_EQ) ? BINOP_EQ : BINOP_NEQ;
        advance(p);
        ASTNode *n     = node_new(NODE_BINOP, line, col);
        n->binop.op    = op;
        n->binop.left  = left;
        n->binop.right = parse_relational(p);
        left = n;
    }
    return left;
}

static ASTNode *parse_and(Parser *p) {
    ASTNode *left = parse_equality(p);
    while (check(p, TOK_AND)) {
        int line = cur(p).line, col = cur(p).col;
        advance(p);
        ASTNode *n     = node_new(NODE_BINOP, line, col);
        n->binop.op    = BINOP_AND;
        n->binop.left  = left;
        n->binop.right = parse_equality(p);
        left = n;
    }
    return left;
}

static ASTNode *parse_or(Parser *p) {
    ASTNode *left = parse_and(p);
    while (check(p, TOK_OR)) {
        int line = cur(p).line, col = cur(p).col;
        advance(p);
        ASTNode *n     = node_new(NODE_BINOP, line, col);
        n->binop.op    = BINOP_OR;
        n->binop.left  = left;
        n->binop.right = parse_and(p);
        left = n;
    }
    return left;
}

static ASTNode *parse_assign(Parser *p) {
    ASTNode *left = parse_or(p);
    if (check(p, TOK_ASSIGN) || check(p, TOK_PLUS_ASSIGN) ||
        check(p, TOK_MINUS_ASSIGN)) {
        int line = cur(p).line, col = cur(p).col;
        TokenType op = cur(p).type;
        advance(p);
        ASTNode *right = parse_assign(p);
        // Desugar += and -= into assign of binop
        if (op != TOK_ASSIGN) {
            ASTNode *binop = node_new(NODE_BINOP, line, col);
            binop->binop.op    = (op == TOK_PLUS_ASSIGN) ? BINOP_ADD : BINOP_SUB;
            binop->binop.left  = left;
            binop->binop.right = right;
            right = binop;
        }
        ASTNode *n       = node_new(NODE_ASSIGN, line, col);
        n->assign.target = left;
        n->assign.value  = right;
        return n;
    }
    return left;
}

static ASTNode *parse_expr(Parser *p) {
    return parse_assign(p);
}

// ── Statement parsing ─────────────────────────────────────────────────────────

static ASTNode *parse_block(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_LBRACE);
    ASTNode *block       = node_new(NODE_BLOCK, line, col);
    block->block.stmts   = NULL;
    block->block.count   = 0;
    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF)) {
        ASTNode *s = parse_stmt(p);
        if (p->had_error) break;
        block->block.stmts = realloc(block->block.stmts,
            (block->block.count + 1) * sizeof(ASTNode *));
        block->block.stmts[block->block.count++] = s;
    }
    expect(p, TOK_RBRACE);
    return block;
}

static ASTNode *parse_let(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_LET);
    ASTNode *n = node_new(NODE_LET, line, col);

    // optional causal modifier before name
    if (check(p, TOK_CAUSAL)) {
        n->let.is_causal = 1;
        advance(p);
    }

    if (!check(p, TOK_IDENT)) {
        error_at(p, cur(p).line, cur(p).col, "expected variable name after 'let'");
        n->let.name = strdup("_err");
    } else {
        n->let.name = strdup(cur(p).value);
        advance(p);
    }
    expect(p, TOK_COLON);
    n->let.type = parse_type(p);

    // If the type itself is causal, mark the let as causal
    if (n->let.type->kind == TYPE_CAUSAL) n->let.is_causal = 1;

    n->let.init = NULL;
    if (match(p, TOK_ASSIGN))
        n->let.init = parse_expr(p);

    expect(p, TOK_SEMICOLON);
    return n;
}

static ASTNode *parse_return(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_RETURN);
    ASTNode *n   = node_new(NODE_RETURN, line, col);
    n->ret.value = NULL;
    if (!check(p, TOK_SEMICOLON))
        n->ret.value = parse_expr(p);
    expect(p, TOK_SEMICOLON);
    return n;
}

static ASTNode *parse_if(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_IF);
    ASTNode *n    = node_new(NODE_IF, line, col);
    n->if_.cond   = parse_expr(p);
    n->if_.then   = parse_block(p);
    n->if_.else_  = NULL;
    if (match(p, TOK_ELSE)) {
        if (check(p, TOK_IF))
            n->if_.else_ = parse_if(p);
        else
            n->if_.else_ = parse_block(p);
    }
    return n;
}

static ASTNode *parse_while(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_WHILE);
    ASTNode *n     = node_new(NODE_WHILE, line, col);
    n->while_.cond = parse_expr(p);
    n->while_.body = parse_block(p);
    return n;
}

static ASTNode *parse_for(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_FOR);
    ASTNode *n = node_new(NODE_FOR, line, col);
    if (!check(p, TOK_IDENT)) {
        error_at(p, cur(p).line, cur(p).col, "expected variable name in 'for'");
        n->for_.var = strdup("_");
    } else {
        n->for_.var = strdup(cur(p).value);
        advance(p);
    }
    expect(p, TOK_IN);
    n->for_.iter = parse_expr(p);
    n->for_.body = parse_block(p);
    return n;
}

static ASTNode *parse_why_stmt(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_WHY);
    ASTNode *n         = node_new(NODE_WHY_STMT, line, col);
    n->why_stmt.subject    = parse_expr(p);
    n->why_stmt.comparand  = NULL;
    if (check(p,TOK_EQ)||check(p,TOK_NEQ)||check(p,TOK_LT)||
        check(p,TOK_GT)||check(p,TOK_LEQ)||check(p,TOK_GEQ)) {
        advance(p);
        n->why_stmt.comparand = parse_expr(p);
    }
    expect(p, TOK_SEMICOLON);
    return n;
}

static ASTNode *parse_stmt(Parser *p) {
    if (check(p, TOK_LET))    return parse_let(p);
    if (check(p, TOK_RETURN)) return parse_return(p);
    if (check(p, TOK_IF))     return parse_if(p);
    if (check(p, TOK_WHILE))  return parse_while(p);
    if (check(p, TOK_FOR))    return parse_for(p);
    if (check(p, TOK_WHY))    return parse_why_stmt(p);
    if (check(p, TOK_LBRACE)) return parse_block(p);

    int line = cur(p).line, col = cur(p).col;
    ASTNode *expr = parse_expr(p);
    expect(p, TOK_SEMICOLON);
    ASTNode *s        = node_new(NODE_EXPR_STMT, line, col);
    s->expr_stmt.expr = expr;
    return s;
}

// ── Top-level declaration parsing ─────────────────────────────────────────────

static ASTNode *parse_fn(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    int is_causal = 0;
    if (check(p, TOK_CAUSAL)) { is_causal = 1; advance(p); }
    expect(p, TOK_FN);
    ASTNode *n = node_new(NODE_FN_DECL, line, col);
    n->fn.is_causal   = is_causal;
    n->fn.params      = NULL;
    n->fn.param_count = 0;

    if (!check(p, TOK_IDENT)) {
        error_at(p, cur(p).line, cur(p).col, "expected function name");
        n->fn.name = strdup("_err");
    } else {
        n->fn.name = strdup(cur(p).value);
        advance(p);
    }
    expect(p, TOK_LPAREN);
    while (!check(p, TOK_RPAREN) && !check(p, TOK_EOF)) {
        Param param = {0};
        if (check(p, TOK_CAUSAL)) { param.is_causal = 1; advance(p); }
        if (!check(p, TOK_IDENT)) {
            error_at(p, cur(p).line, cur(p).col, "expected parameter name");
            param.name = strdup("_");
        } else {
            param.name = strdup(cur(p).value);
            advance(p);
        }
        expect(p, TOK_COLON);
        param.type = parse_type(p);
        if (param.type->kind == TYPE_CAUSAL) param.is_causal = 1;
        n->fn.params = realloc(n->fn.params, (n->fn.param_count + 1) * sizeof(Param));
        n->fn.params[n->fn.param_count++] = param;
        if (!match(p, TOK_COMMA)) break;
    }
    expect(p, TOK_RPAREN);
    expect(p, TOK_ARROW);
    n->fn.ret_type = parse_type(p);
    n->fn.body     = parse_block(p);
    return n;
}

static ASTNode *parse_struct(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_STRUCT);
    ASTNode *n = node_new(NODE_STRUCT_DECL, line, col);
    n->struct_.fields      = NULL;
    n->struct_.field_count = 0;
    if (!check(p, TOK_IDENT)) {
        error_at(p, cur(p).line, cur(p).col, "expected struct name");
        n->struct_.name = strdup("_err");
    } else {
        n->struct_.name = strdup(cur(p).value);
        advance(p);
    }
    expect(p, TOK_LBRACE);
    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF)) {
        StructField f = {0};
        if (!check(p, TOK_IDENT)) {
            error_at(p, cur(p).line, cur(p).col, "expected field name");
            f.name = strdup("_");
        } else {
            f.name = strdup(cur(p).value);
            advance(p);
        }
        expect(p, TOK_COLON);
        f.type = parse_type(p);
        n->struct_.fields = realloc(n->struct_.fields,
            (n->struct_.field_count + 1) * sizeof(StructField));
        n->struct_.fields[n->struct_.field_count++] = f;
        match(p, TOK_COMMA);
    }
    expect(p, TOK_RBRACE);
    return n;
}

static ASTNode *parse_import(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    expect(p, TOK_IMPORT);
    ASTNode *n = node_new(NODE_IMPORT, line, col);
    if (!check(p, TOK_STRING_LIT)) {
        error_at(p, cur(p).line, cur(p).col, "expected path string after 'import'");
        n->import.path = strdup("");
    } else {
        n->import.path = strdup(cur(p).value);
        advance(p);
    }
    match(p, TOK_SEMICOLON);
    return n;
}

static ASTNode *parse_decl(Parser *p) {
    if (check(p, TOK_FN) || (check(p, TOK_CAUSAL) && peek(p).type == TOK_FN))
        return parse_fn(p);
    if (check(p, TOK_STRUCT))  return parse_struct(p);
    if (check(p, TOK_IMPORT))  return parse_import(p);
    // Top-level let / statement
    return parse_stmt(p);
}

// ── Public API ────────────────────────────────────────────────────────────────

Parser parser_new(const char *src) {
    Parser p = {0};
    p.lexer   = lexer_new(src);
    p.current = lexer_next(&p.lexer);
    p.next    = lexer_next(&p.lexer);
    return p;
}

ASTNode *parse_program(Parser *p) {
    int line = cur(p).line, col = cur(p).col;
    ASTNode *prog   = node_new(NODE_PROGRAM, line, col);
    prog->program.decls = NULL;
    prog->program.count = 0;
    while (!check(p, TOK_EOF) && !p->had_error) {
        ASTNode *d = parse_decl(p);
        prog->program.decls = realloc(prog->program.decls,
            (prog->program.count + 1) * sizeof(ASTNode *));
        prog->program.decls[prog->program.count++] = d;
    }
    return prog;
}
