// Probe of docs/UNCLEAR.md (S61). Run: clang++ -std=c++2c -pedantic-errors basic-lookup-qual-general-1-scalar-nested-name.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/basic-lookup-qual-general-1-scalar-nested-name.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0, output ''
// g++: accepted; exit 0, output ''
// kijun: exit 0
// [basic.lookup.qual.general]/1 ("it shall designate a namespace, class, enumeration, or dependent type") against its /4's
// example: `C::I::` and `I1::` designate `int` in the nested-name-specifier of a pseudo-destructor name.
struct C { typedef int I; };
typedef int I1, I2;
int main() { int x = 0; int* p = &x; int* q = &x; p->C::I::~I(); q->I1::~I2(); return 0; }
