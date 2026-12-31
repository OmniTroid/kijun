// Probe of docs/UNCLEAR.md (S74). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-zero-size-base.2.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted (the static_assert holds); g++: accepted
// kijun: ill-formed ([expr.const.core]/2.20.2.1: the base class subobject is not transparently replaceable; catalogue constexpr-placement-new-base-subobject, probe 2)
// The constant evaluators cannot show the lifetime question: the draft makes the placement new-expression non-constant first.
#include <new>
struct E { constexpr int f() const { return 4; } };
struct D : E { int v; };
constexpr int g() { D d{}; new (static_cast<E*>(&d)) E; int r = static_cast<E&>(d).f(); new (&d) D{}; return r; }
static_assert(g() == 4);
int main() {}
