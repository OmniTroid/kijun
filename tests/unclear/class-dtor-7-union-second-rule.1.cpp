// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-dtor-7-union-second-rule.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-7-union-second-rule.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: class-dtor-7-union-second-rule.1.cpp:5:16: error: attempt to use a deleted function
// g++: rejected: class-dtor-7-union-second-rule.1.cpp:5:16: error: use of deleted function ‘U::~U()’
// kijun: ill-formed: line 5: the destructor of the class is deleted 
// [class.dtor]/7's second rule for unions: a variant member with a default member initializer of a class type whose
// destructor is not trivial makes the union's defaulted destructor deleted.
struct S { S() {} ~S() {} int v = 7; };
union U { S s = S(); int i; };
int main() { U u; return u.s.v; }
