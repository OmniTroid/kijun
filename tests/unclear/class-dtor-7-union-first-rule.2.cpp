// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-dtor-7-union-first-rule.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-7-union-first-rule.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 1, output ''
// g++: accepted; exit 1, output ''
// kijun: exit 1 
// [class.dtor]/7's first rule for unions: a user-provided default constructor selected for default-initialization is not
// trivial, so by the letter `U`'s defaulted destructor is deleted.
union U { int a; U() : a(1) {} };
int main() { U u; return u.a; }
