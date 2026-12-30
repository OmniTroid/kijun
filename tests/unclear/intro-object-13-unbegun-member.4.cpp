// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only intro-object-13-unbegun-member.4.cpp (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted; g++: accepted (__builtin_is_implicit_lifetime: W and R are implicit-lifetime classes, S is not)
// kijun: not run (__builtin_is_implicit_lifetime is outside the subset)
struct S { int a; ~S() {} };
struct W { S s; int x; };
static_assert(__builtin_is_implicit_lifetime(W));
static_assert(!__builtin_is_implicit_lifetime(S));
struct R { int& r; int x; };
static_assert(__builtin_is_implicit_lifetime(R));
int main() {}
