// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors expr-add-6-char-arithmetic.2.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/expr-add-6-char-arithmetic.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected, error: static assertion expression is not an integral constant expression
// g++: rejected, error: non-constant condition for static assertion
// kijun: ill-formed (the void* conversion, [expr.const.core]/2, before the arithmetic)
constexpr int f() { int x = 1; unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&x)); return p + 1 != p; }
static_assert(f());
int main() { return 0; }
