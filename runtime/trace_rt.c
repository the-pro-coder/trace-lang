/*
 * Trace runtime library.
 * Compiled separately and linked with generated LLVM IR output.
 *
 * Provides: causal chain management, why-printing, tracing, and I/O built-ins.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

// ── CausalNode ────────────────────────────────────────────────────────────────

typedef struct CausalNode {
    const char       *description;
    const char       *file;
    int32_t           line;
    int32_t           col;
    struct CausalNode *parent;
} CausalNode;

CausalNode *trace_rt_node_new(const char *desc, int32_t line, int32_t col,
                               CausalNode *parent) {
    CausalNode *n = malloc(sizeof(CausalNode));
    n->description = desc;
    n->file        = "<source>";
    n->line        = line;
    n->col         = col;
    n->parent      = parent;
    return n;
}

// ── why — walk and print the causal chain ─────────────────────────────────────

void trace_rt_why(CausalNode *chain) {
    if (!chain) {
        printf("[why] no causal information available\n");
        return;
    }
    printf("[why] causal chain (most recent first):\n");
    int depth = 0;
    for (CausalNode *n = chain; n; n = n->parent) {
        for (int i = 0; i < depth; i++) printf("  ");
        printf("  <- %s  (line %d, col %d)\n",
               n->description ? n->description : "?",
               n->line, n->col);
        depth++;
    }
}

// ── trace — print value and its chain ────────────────────────────────────────

void trace_rt_trace_int(int64_t value, CausalNode *chain) {
    printf("[trace] %lld", (long long)value);
    if (chain && chain->description)
        printf("  <- %s", chain->description);
    printf("\n");
}

void trace_rt_trace_float(double value, CausalNode *chain) {
    printf("[trace] %g", value);
    if (chain && chain->description)
        printf("  <- %s", chain->description);
    printf("\n");
}

// ── I/O built-ins ────────────────────────────────────────────────────────────

void trace_rt_print_int(int64_t v)  { printf("%lld", (long long)v); }
void trace_rt_print_float(double v) { printf("%g", v); }
void trace_rt_print_bool(int8_t v)  { printf("%s", v ? "true" : "false"); }
void trace_rt_print_str(const char *s)  { printf("%s", s ? s : ""); }
void trace_rt_println(void)         { printf("\n"); }

char *trace_rt_read(void) {
    char *buf = malloc(4096);
    if (!fgets(buf, 4096, stdin)) { buf[0] = '\0'; }
    // strip trailing newline
    size_t len = strlen(buf);
    if (len > 0 && buf[len-1] == '\n') buf[len-1] = '\0';
    return buf;
}

int64_t trace_rt_len(const char *s) {
    return s ? (int64_t)strlen(s) : 0;
}

int64_t trace_rt_str_to_int(const char *s) {
    return s ? atoll(s) : 0;
}
