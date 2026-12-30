// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors intro-object-13-unbegun-member.3.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 2 (-O0, -O2; the sanitizers report nothing); g++: the same
// kijun: undefined, [basic.life]/8 (tests/run/ub-implicit-object-non-implicit-lifetime-member-access.cpp)
// expect: undefined
// [basic.life]/8, [intro.object]/13's note (S71): implicit object creation creates the aggregate W without starting the lifetime of
// its member of a class that is not an implicit-lifetime class; under every set of implicitly created objects that member is
// outside its lifetime (no object of such a class is ever created implicitly), so the write to w->s.a is undefined
struct S { int a; ~S() {} };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; w->s.a = 2; int r = w->s.a; operator delete(w); return r; }
