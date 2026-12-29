// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-dtor-7-anonymous-union-member.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-7-anonymous-union-member.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: class-dtor-7-anonymous-union-member.1.cpp:6:16: error: attempt to use a deleted function
// g++: rejected: class-dtor-7-anonymous-union-member.1.cpp:6:16: error: use of deleted function ‘X::~X()’
// kijun: exit 7 
// [class.dtor]/7, /8 for a class that is not a union: only non-variant subobjects count; its anonymous union member's
// destructor is trivial (/8: "either X is a union"), so the class's is trivial, though the variant member's is not.
extern "C" int putchar(int);
struct S { S() : v(7) {} ~S() { putchar('~'); } int v; };
struct X { union { S s; int i; }; X() : s() {} };
int main() { X x; return x.s.v; }
