// Probe of docs/UNCLEAR.md (S61). Run: clang++ -std=c++2c -pedantic-errors class-dtor-18-trivial-implicit-destruction.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-18-trivial-implicit-destruction.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0, output ''
// g++: accepted; exit 0, output ''
// kijun: undefined: an object whose lifetime an explicit destructor call ended is destroyed again, its trivial destructor invoked (MODEL.md 9.1 [I]) [class.dtor]/18
// [class.dtor]/14, /18, [basic.life]/11: an automatic object of a class with a trivial destructor destroyed explicitly, then
// its block exits; nothing observes the second, trivial, destructor invocation at run time.
struct S { int v; };
int main() { { S s{1}; s.~S(); } return 0; }
