// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors intro-object-13-unbegun-member.1.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 0; g++: accepted, exit 0
// kijun: exit 0 (tests/run/implicit-object-non-implicit-lifetime-member.cpp)
// expect: exit 0
// [intro.object]/13's note (S71; before, a stop): an implicit-lifetime aggregate with a member of a class that is not an
// implicit-lifetime class: implicit object creation creates the aggregate and starts the lifetime of its int member, not that of
// the member of class type (Alloc.unbegun), so the access to w->x is defined
struct S { int a; ~S() {} };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; int r = w->x; operator delete(w); return r - 1; }
