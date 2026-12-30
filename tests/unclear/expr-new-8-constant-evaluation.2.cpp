// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-new-8-constant-evaluation.2.cpp (and g++);
// kijun: build/kijun run tests/unclear/expr-new-8-constant-evaluation.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected, error: static assertion expression is not an integral constant expression
// g++: accepted, exit 0 (the exception object constructed and destroyed within the evaluation)
// kijun: not in the reference yet (an invalid bound within a try block of the evaluation, slice 4)
#include <new>
constexpr int f(int n) { try { int* p = new int[n]; delete[] p; } catch (const std::bad_array_new_length&) { return 2; } return 1; }
static_assert(f(-1) == 2);
int main() { return 0; }
