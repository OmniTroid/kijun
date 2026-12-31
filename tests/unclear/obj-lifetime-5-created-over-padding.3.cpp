// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only obj-lifetime-5-created-over-padding.3.cpp (and g++).
// Observed 2026-12-31: clang 21.1.8 rejects, "static assertion expression is not an integral constant expression"; GCC 16.2.0
// rejects, "non-constant condition for static assertion": std::bit_cast from an S takes its padding bits as indeterminate (reading
// (b) for bit_cast itself, whose 'from' is the old object). kijun: no std::bit_cast.
#include <bit>
struct S { char a; int b; };
struct T { int x; int y; };
constexpr S s{1, 2};
static_assert(std::bit_cast<T>(s).x == 1);
int main() { return 0; }
