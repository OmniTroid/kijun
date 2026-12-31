// Probe of docs/UNCLEAR.md (S80). Run: clang++ -std=c++2c -pedantic-errors conv-lval-3-char-access.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/conv-lval-3-char-access.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing): byte 0 of 1.0f's encoding 0x3f800000, not the value 1 congruent to 1.0
// g++: the same
// kijun: exit 0 (MODEL.md 9.1's S80 [I]: byte 0 of the representation)
int main() { float f = 1.0f; return *static_cast<unsigned char*>(static_cast<void*>(&f)); }
