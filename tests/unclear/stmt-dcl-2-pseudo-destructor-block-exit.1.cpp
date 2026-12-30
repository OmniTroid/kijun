// Probe of docs/UNCLEAR.md (S61). Run: clang++ -std=c++2c -pedantic-errors stmt-dcl-2-pseudo-destructor-block-exit.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/stmt-dcl-2-pseudo-destructor-block-exit.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0, output ''
// g++: accepted; exit 0, output ''
// kijun: exit 0
// [expr.call]/4, [basic.life]/2, [stmt.dcl]/2: a pseudo-destructor call ends the lifetime of an automatic object of scalar type,
// then its block exits and "destroys" it again; nothing observes it at run time.
using I = int;
int main() { int i = 1; i.~I(); return 0; }
