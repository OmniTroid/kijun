// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only dcl-init-list-3-braced-padding.2.cpp (and g++).
// Observed 2026-12-31: clang 21.1.8 rejects line 4 (g(), the value-initialized one), "static assertion expression is not an integral
// constant expression"; GCC 16.2.0 rejects line 4, "non-constant condition for static assertion": bit_cast's result bits from padding
// are indeterminate whatever the padding holds ([bit.cast]/2), so the probe cannot tell the readings apart in constant evaluation.
struct B { unsigned a : 3; };
constexpr B f() { B b{}; return b; }
constexpr B g() { B b = B(); return b; }
static_assert(__builtin_bit_cast(unsigned, g()) == 0);
static_assert(__builtin_bit_cast(unsigned, f()) == 0);
int main() { return 0; }
