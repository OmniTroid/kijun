// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors basic-life-10-replace-after-reuse.2.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 0, output ~ (at -O0 and -O2; -fsanitize=address,undefined reports nothing)
// g++: the same
// kijun: exit 0, output ~ (reading (a): `s` designates the new S, whose destructor block exit runs)
#include <new>
extern "C" int putchar(int);
struct S { int x; S() : x(1) {} ~S() { putchar('~'); } };
int main() { { S s; new (&s) float(1); new (&s) S; s.x = 3; } return 0; }
