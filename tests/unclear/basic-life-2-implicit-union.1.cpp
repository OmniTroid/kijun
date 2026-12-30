// Probe of docs/UNCLEAR.md (S68). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only basic-life-2-implicit-union.1.cpp
// (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted (the union is an implicit-lifetime class)
// g++: accepted (the same)
// kijun: not applicable (a compiler builtin)
union U { int i; float f; };
static_assert(__builtin_is_implicit_lifetime(U));
int main() {}
