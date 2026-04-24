#ifndef CAUSAL_H
#define CAUSAL_H

#include <stdint.h>

// Runtime causal chain node — embedded into every causal value at runtime.
// The compiler emits code to build these chains; why/trace queries walk them.
typedef struct CausalNode {
    const char      *description;  // human-readable origin label
    const char      *file;
    int32_t          line;
    int32_t          col;
    struct CausalNode *parent;     // previous node in the chain (NULL = root)
} CausalNode;

// Tagged union for causal values in the runtime.
typedef struct { int64_t    value; CausalNode *chain; } causal_int;
typedef struct { double     value; CausalNode *chain; } causal_float;
typedef struct { int8_t     value; CausalNode *chain; } causal_bool;
typedef struct { char      *value; CausalNode *chain; } causal_string;

// Opcodes used in the LLVM IR declarations section.
#define TRACE_RT_PREFIX "@trace_rt_"

#endif // CAUSAL_H
