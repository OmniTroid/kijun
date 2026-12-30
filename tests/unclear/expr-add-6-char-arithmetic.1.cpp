// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors expr-add-6-char-arithmetic.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/expr-add-6-char-arithmetic.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing)
// g++: accepted; exit 0 (the same)
// kijun: not in the reference yet (pointer arithmetic on a pointer to unsigned char over an int)
int main() { int x = 1; unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&x)); unsigned char* q = p + 1; return q != p ? 0 : 1; }
