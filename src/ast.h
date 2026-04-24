#ifndef AST_H
#define AST_H

#include <stddef.h>

// ── Type system ──────────────────────────────────────────────────────────────

typedef enum {
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_BOOL,
    TYPE_STRING,
    TYPE_VOID,
    TYPE_STRUCT,
    TYPE_CAUSAL,   // wraps an inner TypeInfo
    TYPE_UNKNOWN,  // before type-check
} TypeKind;

typedef struct TypeInfo TypeInfo;
struct TypeInfo {
    TypeKind  kind;
    char     *name;     // struct name when kind == TYPE_STRUCT
    TypeInfo *inner;    // wrapped type when kind == TYPE_CAUSAL
};

TypeInfo *type_new(TypeKind kind);
TypeInfo *type_causal(TypeInfo *inner);
TypeInfo *type_struct(const char *name);
void      type_free(TypeInfo *t);
int       type_equals(const TypeInfo *a, const TypeInfo *b);
char     *type_to_str(const TypeInfo *t);  // caller frees

// ── AST node kinds ───────────────────────────────────────────────────────────

typedef enum {
    // Expressions
    NODE_INT_LIT,
    NODE_FLOAT_LIT,
    NODE_STRING_LIT,
    NODE_BOOL_LIT,
    NODE_IDENT,
    NODE_BINOP,
    NODE_UNOP,
    NODE_CALL,
    NODE_FIELD_ACCESS,
    NODE_INDEX,
    NODE_ASSIGN,
    NODE_CAUSE_EXPR,   // cause "label" { block }  → annotates a causal scope
    NODE_TRACE_EXPR,   // trace <expr>
    NODE_WHY_EXPR,     // why <expr>  (expression form, returns string chain)

    // Statements
    NODE_LET,          // let name: type = expr
    NODE_RETURN,
    NODE_IF,
    NODE_WHILE,
    NODE_FOR,
    NODE_BLOCK,
    NODE_EXPR_STMT,
    NODE_WHY_STMT,     // why <expr>;   or   why <expr> == <expr>;

    // Top-level declarations
    NODE_FN_DECL,
    NODE_STRUCT_DECL,
    NODE_IMPORT,

    // Root
    NODE_PROGRAM,
} NodeKind;

typedef enum {
    BINOP_ADD, BINOP_SUB, BINOP_MUL, BINOP_DIV, BINOP_MOD,
    BINOP_EQ,  BINOP_NEQ,
    BINOP_LT,  BINOP_GT,  BINOP_LEQ, BINOP_GEQ,
    BINOP_AND, BINOP_OR,
} BinOpKind;

typedef enum {
    UNOP_NEG,
    UNOP_NOT,
} UnOpKind;

// ── Node structs ─────────────────────────────────────────────────────────────

typedef struct ASTNode ASTNode;

typedef struct {
    char     *name;
    TypeInfo *type;
    int       is_causal;  // 1 if declared causal
} Param;

typedef struct {
    char     *name;
    TypeInfo *type;
} StructField;

struct ASTNode {
    NodeKind  kind;
    int       line, col;
    TypeInfo *resolved_type;  // filled in by type-checker
    int       prescan_id;     // sid+1 assigned by codegen prescan pass (0 = unvisited)

    union {
        // Literals
        long long  int_val;
        double     float_val;
        char      *str_val;   // STRING_LIT, IDENT — heap-allocated
        int        bool_val;

        // Binary / unary ops
        struct { BinOpKind op; ASTNode *left; ASTNode *right; } binop;
        struct { UnOpKind  op; ASTNode *operand;              } unop;

        // Function call
        struct {
            ASTNode  *callee;
            ASTNode **args;
            size_t    arg_count;
        } call;

        // Field access  a.b
        struct { ASTNode *object; char *field; } field;

        // Index   a[i]
        struct { ASTNode *object; ASTNode *index; } index;

        // Assignment  a = b
        struct { ASTNode *target; ASTNode *value; } assign;

        // cause "label" block
        struct { char *label; ASTNode *body; } cause_expr;

        // trace expr
        struct { ASTNode *expr; } trace;

        // why expr  /  why expr == expr
        struct { ASTNode *subject; ASTNode *comparand; } why;  // comparand may be NULL

        // let name: type = expr
        struct {
            char     *name;
            TypeInfo *type;
            ASTNode  *init;
            int       is_causal;
        } let;

        // return expr
        struct { ASTNode *value; } ret;   // value may be NULL

        // if cond { then } else { else_ }
        struct { ASTNode *cond; ASTNode *then; ASTNode *else_; } if_;

        // while cond { body }
        struct { ASTNode *cond; ASTNode *body; } while_;

        // for var in iter { body }
        struct { char *var; ASTNode *iter; ASTNode *body; } for_;

        // block { stmts... }
        struct { ASTNode **stmts; size_t count; } block;

        // expr stmt
        struct { ASTNode *expr; } expr_stmt;

        // why stmt
        struct { ASTNode *subject; ASTNode *comparand; } why_stmt;

        // fn decl
        struct {
            char     *name;
            Param    *params;
            size_t    param_count;
            TypeInfo *ret_type;
            ASTNode  *body;
            int       is_causal;
        } fn;

        // struct decl
        struct {
            char         *name;
            StructField  *fields;
            size_t        field_count;
        } struct_;

        // import
        struct { char *path; } import;

        // program
        struct { ASTNode **decls; size_t count; } program;
    };
};

ASTNode *node_new(NodeKind kind, int line, int col);
void     node_free(ASTNode *n);

#endif // AST_H
