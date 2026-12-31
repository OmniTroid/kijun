// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only basic-start-static-2-constant-padding.2.cpp (and g++).
// Observed 2026-12-31: clang 21.1.8 rejects, "static assertion expression is not an integral constant expression"; GCC 16.2.0
// rejects, "non-constant condition for static assertion" (bit_cast's rule: a result bit from a padding bit of the source is
// indeterminate, [bit.cast]/2, whatever the padding holds). kijun: no __builtin_bit_cast.
struct B { unsigned a : 3; };
constexpr B b{5};
static_assert(__builtin_bit_cast(unsigned, b) == 5);
int main() { return 0; }
