// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-dtor-7-union-first-rule.3.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-7-union-first-rule.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: class-dtor-7-union-first-rule.3.cpp:7:3: error: attempt to use a deleted function
// g++: rejected: class-dtor-7-union-first-rule.3.cpp:7:3: error: use of deleted function ‘U::~U()’
// kijun: Sexit 7 
// [class.dtor]/7's first rule for unions, with a variant member whose destructor is not trivial: deleted by the letter
// (and by the rule before P3074R7); kijun's policy does not apply the rule, its second rule does not apply (no default
// member initializer), so the destructor is trivial and the program well-formed.
extern "C" int putchar(int);
struct S { S() { putchar('S'); } ~S() { putchar('~'); } int v = 7; };
union U { S s; int i; U() : s() {} };
U u;
int main() { return u.s.v; }
