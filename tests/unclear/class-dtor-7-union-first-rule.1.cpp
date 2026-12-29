// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-dtor-7-union-first-rule.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-7-union-first-rule.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 5, output ''
// g++: accepted; exit 5, output ''
// kijun: exit 5 
// [class.dtor]/7's first rule for unions (CWG2999, CWG3189): `U`'s default constructor is not trivial (a default member
// initializer, [class.default.ctor]/3), so by the letter its defaulted destructor is deleted and `U u;` ill-formed.
union U { int a = 5; };
int main() { U u; return u.a; }
