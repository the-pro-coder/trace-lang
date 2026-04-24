CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -g -Isrc
SRCS    = src/main.c src/lexer.c src/ast.c src/parser.c \
          src/typechecker.c src/codegen.c
TARGET  = trc

.PHONY: all clean run-hello run-demo

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^

# Compile a .tr file to LLVM IR, then link with the runtime and run
run-hello: $(TARGET)
	./$(TARGET) examples/hello.tr -o examples/hello.ll
	clang examples/hello.ll runtime/trace_rt.c -o examples/hello
	./examples/hello

run-demo: $(TARGET)
	./$(TARGET) examples/causal_demo.tr -o examples/causal_demo.ll
	clang examples/causal_demo.ll runtime/trace_rt.c -o examples/causal_demo
	./examples/causal_demo

# Lex only (debug tokenizer)
lex-hello: $(TARGET)
	./$(TARGET) --lex examples/hello.tr

# Parse only
parse-hello: $(TARGET)
	./$(TARGET) --parse examples/hello.tr

# Type-check only
typecheck-hello: $(TARGET)
	./$(TARGET) --typecheck examples/hello.tr

clean:
	rm -f $(TARGET) examples/*.ll examples/hello examples/causal_demo
