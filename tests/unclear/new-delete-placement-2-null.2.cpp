// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors new-delete-placement-2-null.2.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/new-delete-placement-2-null.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0
// g++: accepted; exit 0
// kijun: exit 0 (the constant evaluation returns the argument)
#include <new>
constexpr bool f() { return operator new(sizeof(int), static_cast<void*>(nullptr)) == nullptr; }
static_assert(f());
int main() { return 0; }
