// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-base-init-14-variant-member.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-base-init-14-variant-member.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 1, output ''
// g++: accepted; exit 1, output ''
// kijun: exit 1 
// [class.base.init]/14 for a variant member of an anonymous union member, not initialized by the constructor.
struct D { ~D() = delete; };
struct X { union { D d; int i; }; X() : i(1) {} ~X() {} };
int main() { X x; return x.i; }
