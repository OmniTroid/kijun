// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors basic-lval-11-char-signed-char.2.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/basic-lval-11-char-signed-char.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing)
// g++: accepted; exit 0 (the same)
// kijun: undefined ([basic.lval]/11)
int main() { char c = 5; *static_cast<signed char*>(static_cast<void*>(&c)) = 9; return c == 9 ? 0 : 1; }
