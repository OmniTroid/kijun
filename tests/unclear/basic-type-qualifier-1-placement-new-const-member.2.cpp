// Probe of docs/UNCLEAR.md (S62). Run: clang++ -std=c++2c -pedantic-errors basic-type-qualifier-1-placement-new-const-member.2.cpp && ./a.out; echo $? (also with -O2, and the same with g++);
// kijun: build/kijun run tests/unclear/basic-type-qualifier-1-placement-new-const-member.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: 5:15: error: static assertion expression is not an integral constant expression; 4:41: note: modification of object of const-qualified type 'const int' is not allowed in a constant expression (at the new-expression)
// g++: rejected: 5:19: error: non-constant condition for static assertion; 4:81: error: modifying a const object '* p' is not allowed in a constant expression (at the assignment)
// kijun: ill-formed (the modification is undefined)
// The same in a constant expression.
#include <new>
struct S { const int c; int k; };
constexpr int f() { S s{1, 2}; int* p = new (const_cast<int*>(&s.c)) int(5); *p = 6; return s.c; }
static_assert(f() == 6);
int main() { return f(); }
