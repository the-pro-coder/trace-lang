# Trace compiler build script for Windows (PowerShell)
# Usage: .\build.ps1 [target]
# Targets: all (default), run-hello, run-demo, lex-hello, parse-hello, typecheck-hello, clean

param([string]$Target = "all")

$CC     = "gcc"
$CFLAGS = "-Wall -Wextra -std=c11 -g -Isrc"
$SRCS   = "src/main.c src/lexer.c src/ast.c src/parser.c src/typechecker.c src/codegen.c"
$BINARY = "trc.exe"

function Build {
    Write-Host "Building $BINARY..." -ForegroundColor Cyan
    $srcList = $SRCS -split ' '
    & $CC ($CFLAGS -split ' ') -o $BINARY $srcList
    if ($LASTEXITCODE -eq 0) { Write-Host "Build OK -> $BINARY" -ForegroundColor Green }
    else { Write-Host "Build FAILED" -ForegroundColor Red; exit 1 }
}

function Compile-Example($src, $out_ll, $out_bin) {
    Write-Host "Compiling $src..." -ForegroundColor Cyan
    & ".\$BINARY" $src -o $out_ll
    if ($LASTEXITCODE -ne 0) { Write-Host "trc failed (exit $LASTEXITCODE)" -ForegroundColor Red; exit 1 }
    Write-Host "Linking $out_bin..." -ForegroundColor Cyan
    & clang $out_ll runtime/trace_rt.c -o $out_bin
    if ($LASTEXITCODE -ne 0) { Write-Host "clang link failed" -ForegroundColor Red; exit 1 }
}

switch ($Target) {
    "all" {
        Build
    }
    "run-hello" {
        Build
        Compile-Example "examples/hello.tr" "examples/hello.ll" "examples/hello.exe"
        Write-Host "Running hello..." -ForegroundColor Cyan
        .\examples\hello.exe
    }
    "run-demo" {
        Build
        Compile-Example "examples/causal_demo.tr" "examples/causal_demo.ll" "examples/causal_demo.exe"
        Write-Host "Running causal_demo..." -ForegroundColor Cyan
        .\examples\causal_demo.exe
    }
    "run-calc" {
        Build
        Compile-Example "examples/calculator.tr" "examples/calculator.ll" "examples/calculator.exe"
        Write-Host "Running calculator..." -ForegroundColor Cyan
        .\examples\calculator.exe
    }
    "lex-hello" {
        Build
        .\$BINARY --lex examples/hello.tr
    }
    "parse-hello" {
        Build
        .\$BINARY --parse examples/hello.tr
    }
    "typecheck-hello" {
        Build
        .\$BINARY --typecheck examples/hello.tr
    }
    "clean" {
        Remove-Item -ErrorAction SilentlyContinue $BINARY
        Remove-Item -ErrorAction SilentlyContinue examples/*.ll
        Remove-Item -ErrorAction SilentlyContinue examples/hello.exe
        Remove-Item -ErrorAction SilentlyContinue examples/causal_demo.exe
        Write-Host "Cleaned." -ForegroundColor Green
    }
    default {
        Write-Host "Unknown target: $Target" -ForegroundColor Red
        Write-Host "Targets: all, run-hello, run-demo, lex-hello, parse-hello, typecheck-hello, clean"
    }
}
