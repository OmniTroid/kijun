// Probe of docs/UNCLEAR.md (S83). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only union-padding-zero-initialization.4.cpp (and g++).
// Observed 2027-01-01: clang 21.1.8 rejects, "static assertion expression is not an integral constant expression"; GCC 16.2.0
// rejects, "non-constant condition for static assertion" ('__builtin_bit_cast' is not a constant expression because 'U' is a union type).
// union-padding-zero-initialization.4: constant evaluation of the bytes beyond the first member after value-initialization
union U { char c; int i; };
struct B { unsigned char b[4]; };
constexpr B f() { U u = U(); return __builtin_bit_cast(B, u); }
static_assert(f().b[1] == 0);
int main() { return 0; }
