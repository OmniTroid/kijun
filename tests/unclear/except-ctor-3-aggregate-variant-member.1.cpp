// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors except-ctor-3-aggregate-variant-member.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/except-ctor-3-aggregate-variant-member.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: except-ctor-3-aggregate-variant-member.1.cpp:7:28: error: attempt to use a deleted function
// g++: rejected: except-ctor-3-aggregate-variant-member.1.cpp:7:36: error: use of deleted function ‘X::<unnamed union>::~<constructor>()’
// kijun: S~cexit 0 
// [except.ctor]/3: the variant member an anonymous union element's `{}` initializes ([dcl.init.aggr]/6: its first member),
// nominated by no designator: known to be initialized ("its initialization is specified in [dcl.init.aggr]")?
extern "C" int putchar(int);
struct S { S() { putchar('S'); } ~S() { putchar('~'); } };
int g() { throw 1; }
struct X { union { S s; int i; }; int t; ~X() {} };
int main() { try { X x = { {}, g() }; } catch (int) { putchar('c'); } }
