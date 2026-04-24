#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lexer.h"
#include "parser.h"
#include "typechecker.h"
#include "codegen.h"

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "trc: cannot open '%s'\n", path); return NULL; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    char *buf = malloc(size + 1);
    fread(buf, 1, size, f);
    buf[size] = '\0';
    fclose(f);
    return buf;
}

static void usage(const char *prog) {
    fprintf(stderr,
        "Trace compiler (trc) v0.1.0\n"
        "Usage: %s [options] <source.tr>\n"
        "Options:\n"
        "  -o <file>     Output file (default: out.ll)\n"
        "  --lex         Print tokens and exit\n"
        "  --parse       Print parse success and exit\n"
        "  --typecheck   Run type checker only\n"
        "  --help        Show this message\n", prog);
}

int main(int argc, char **argv) {
    const char *input_file  = NULL;
    const char *output_file = "out.ll";
    int mode_lex       = 0;
    int mode_parse     = 0;
    int mode_typecheck = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0)    { usage(argv[0]); return 0; }
        if (strcmp(argv[i], "--lex") == 0)      { mode_lex = 1; continue; }
        if (strcmp(argv[i], "--parse") == 0)    { mode_parse = 1; continue; }
        if (strcmp(argv[i], "--typecheck") == 0){ mode_typecheck = 1; continue; }
        if (strcmp(argv[i], "-o") == 0 && i+1 < argc) { output_file = argv[++i]; continue; }
        if (argv[i][0] != '-') { input_file = argv[i]; continue; }
        fprintf(stderr, "trc: unknown option '%s'\n", argv[i]);
        usage(argv[0]);
        return 1;
    }

    if (!input_file) {
        fprintf(stderr, "trc: no input file\n");
        usage(argv[0]);
        return 1;
    }

    char *src = read_file(input_file);
    if (!src) return 1;

    // ── Lex mode ──────────────────────────────────────────────────────────────
    if (mode_lex) {
        Lexer l = lexer_new(src);
        Token t;
        while ((t = lexer_next(&l)).type != TOK_EOF) {
            printf("%3d:%-3d  %-14s  %s\n",
                t.line, t.col,
                token_type_name(t.type),
                t.value ? t.value : "");
            token_free(&t);
        }
        free(src);
        return 0;
    }

    // ── Parse ─────────────────────────────────────────────────────────────────
    Parser parser = parser_new(src);
    ASTNode *program = parse_program(&parser);

    if (parser.had_error) {
        free(src);
        node_free(program);
        return 1;
    }
    if (mode_parse) {
        printf("trc: parse OK — %zu top-level declarations\n",
               program->program.count);
        node_free(program);
        free(src);
        return 0;
    }

    // ── Type check ────────────────────────────────────────────────────────────
    TypeChecker tc = typecheck_new();
    typecheck_program(&tc, program);

    if (tc.had_error) {
        node_free(program);
        free(src);
        return 1;
    }
    if (mode_typecheck) {
        printf("trc: type check OK\n");
        node_free(program);
        free(src);
        return 0;
    }

    // ── Code generation ───────────────────────────────────────────────────────
    FILE *out = fopen(output_file, "w");
    if (!out) {
        fprintf(stderr, "trc: cannot open output file '%s'\n", output_file);
        node_free(program);
        free(src);
        return 1;
    }

    CodeGen cg = codegen_new(out);
    codegen_program(&cg, program);
    fclose(out);

    if (cg.had_error) {
        fprintf(stderr, "trc: code generation failed\n");
        node_free(program);
        free(src);
        return 1;
    }

    printf("trc: compiled '%s' → '%s'\n", input_file, output_file);
    printf("       link with: clang %s runtime/trace_rt.c -o program\n", output_file);

    node_free(program);
    free(src);
    return 0;
}
