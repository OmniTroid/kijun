// Probe of docs/UNCLEAR.md (S68). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only class-prop-8-deleted-destructor.1.cpp
// (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted (every static_assert holds)
// g++: accepted (every static_assert holds)
// kijun: not applicable (__builtin_is_implicit_lifetime is a compiler builtin); its reading is tests/run/implicit-object-deleted-destructor.cpp
struct X { int a, b; ~X() = delete; };   // [ub:intro.object.implicit.pointer]'s X: an aggregate, its destructor not user-provided
struct Y { int a; Y() {} };              // a user-provided default constructor, a trivial copy constructor: implicit-lifetime
struct Z { int a; ~Z() {} };             // a user-provided destructor: not implicit-lifetime
static_assert(__builtin_is_implicit_lifetime(X));
static_assert(__builtin_is_implicit_lifetime(Y));
static_assert(!__builtin_is_implicit_lifetime(Z));
int main() {}
