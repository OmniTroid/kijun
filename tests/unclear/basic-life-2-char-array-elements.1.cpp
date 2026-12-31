// Probe of docs/UNCLEAR.md (S80). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-char-array-elements.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/basic-life-2-char-array-elements.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing): w.c[0] reads the int's byte 0, 3
// g++: the same
// kijun: undefined ([basic.life]/2, /8: the element's lifetime ended when the int reused its storage)
#include <new>
struct W { int pad; unsigned char c[4]; };
int main() { W w{}; new (w.c) int(3); return w.c[0] == 3 ? 0 : 1; }
