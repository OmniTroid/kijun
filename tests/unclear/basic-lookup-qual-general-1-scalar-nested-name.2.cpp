// Probe of docs/UNCLEAR.md (S61). Run: clang++ -std=c++2c -pedantic-errors basic-lookup-qual-general-1-scalar-nested-name.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/basic-lookup-qual-general-1-scalar-nested-name.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0, output ''
// g++: accepted; exit 0, output ''
// kijun: exit 0
// The same for [expr.prim.id.dtor]/3's `0 .T::~T()` and [class.dtor]/19's note `p->I::~I()`.
typedef int I;
using T = int;
int main() { 0 .T::~T(); int x = 0; I* p = &x; p->I::~I(); return 0; }
