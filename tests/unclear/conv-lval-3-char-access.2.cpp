// Probe of docs/UNCLEAR.md (S80). Run: clang++ -std=c++2c -pedantic-errors conv-lval-3-char-access.2.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/conv-lval-3-char-access.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing): x is 256, byte 0 replaced, not 0 as [expr.assign]/2's congruence gives
// g++: the same
// kijun: stops at the write (the two readings differ)
int main() { int x = 257; *static_cast<unsigned char*>(static_cast<void*>(&x)) = 0; return x == 256 ? 0 : x == 0 ? 1 : 2; }
