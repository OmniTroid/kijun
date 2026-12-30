// Probe of docs/UNCLEAR.md (S63). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.2.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-delete-2-placement-new.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 2
// g++: accepted; exit 2
// kijun: exit 2 (the static_assert-declaration holds)
#include <new>
struct S { int v; constexpr S(int x) : v(x) {} constexpr ~S() {} };
constexpr int f() { S* p = new S(1); p->~S(); S* q = new (p) S(2); int v = q->v; delete q; return v; }
static_assert(f() == 2);
int main() { return f(); }
