// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-new-8-constant-evaluation.1.cpp (and g++);
// kijun: build/kijun run tests/unclear/expr-new-8-constant-evaluation.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected, error: static assertion expression is not an integral constant expression (note: cannot allocate array; evaluated array bound -1 is negative)
// g++: rejected, error: non-constant condition for static assertion ('void __cxa_throw_bad_array_new_length()' called without 'std::bad_array_new_length' being defined)
// kijun: ill-formed (it would throw a std::bad_array_new_length where no definition of the exception type is reachable, [expr.const.core]/2)
constexpr int f(int n) { int* p = new int[n]; delete[] p; return 1; }
static_assert(f(-1) == 1);
int main() { return 0; }
