// Probe of docs/UNCLEAR.md (S80). Run: clang++ -std=c++2c -pedantic-errors conv-lval-3-char-access.3.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/conv-lval-3-char-access.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: "static assertion expression is not an integral constant expression" (note: cast from 'void *' is not allowed in a constant expression)
// g++: rejected: "non-constant condition for static assertion"
// kijun: ill-formed ([expr.const.core]/2's conversion from void*)
constexpr int f() { int x = 257; return *static_cast<unsigned char*>(static_cast<void*>(&x)); }
static_assert(f() == 1);
int main() { }
