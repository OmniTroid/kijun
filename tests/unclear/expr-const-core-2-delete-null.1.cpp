// Probe of docs/UNCLEAR.md (S63). Run: clang++ -std=c++2c -pedantic-errors expr-const-core-2-delete-null.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-const-core-2-delete-null.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 1
// g++: accepted; exit 1
// kijun: ill-formed ([expr.const.core]/2: a delete-expression that does not deallocate a region of storage allocated within its evaluation)
constexpr int f() { int* p = nullptr; delete p; return 1; }
static_assert(f() == 1);
int main() { return f(); }
