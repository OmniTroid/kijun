// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors intro-object-16-unsigned-char-array.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-16-unsigned-char-array.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing)
// g++: accepted; exit 0 (the same)
// kijun: undefined ([basic.lval]/11: the pointer from void* points to the element w.c[0])
struct W { int pad; unsigned char c[4]; };
int main() { W w{}; *static_cast<int*>(static_cast<void*>(w.c)) = 3; return *static_cast<int*>(static_cast<void*>(w.c)) == 3 ? 0 : 1; }
