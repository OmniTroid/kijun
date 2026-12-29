// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors except-ctor-3-aggregate-variant-member.3.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/except-ctor-3-aggregate-variant-member.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: except-ctor-3-aggregate-variant-member.3.cpp:7:24: error: attempt to use a deleted function
// g++: rejected: except-ctor-3-aggregate-variant-member.3.cpp:7:29: error: use of deleted function ‘U::~U()’
// kijun: Scexit 0 
// [except.ctor]/3: the member of a named union element `u` that its aggregate initialization initializes: `u` is known to be
// initialized and its destructor is trivial; is `u.s`, "specified in [dcl.init.aggr]" as part of the enclosing initialization?
extern "C" int putchar(int);
struct S { S() { putchar('S'); } ~S() { putchar('~'); } };
int g() { throw 1; }
union U { S s; int i; };
struct Y { U u; int t; ~Y() {} };
int main() { try { Y y = { {S()}, g() }; } catch (int) { putchar('c'); } }
