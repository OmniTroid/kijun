// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors intro-object-13-unbegun-member.2.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 0; g++: accepted, exit 0
// kijun: exit 0 (tests/run/implicit-object-reference-member.cpp)
// expect: exit 0
// [intro.object]/13, [class.prop]/8, [basic.life]/3 (S71): an aggregate with a reference member is an implicit-lifetime class;
// implicit object creation creates it, the reference's lifetime not begun (no initialization binds it, Alloc.unbegun), and the
// access to its int member is defined
struct W { int& r; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; int r = w->x; operator delete(w); return r - 1; }
