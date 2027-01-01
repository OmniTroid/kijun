// [class.union.general]/5 (S87): constant evaluation of the created member's bytes by std::bit_cast (outside kijun's subset).
// clang++ -std=c++2c -pedantic-errors -fsyntax-only FILE; g++ likewise.
// Clang 21.1.8: rejected, "static assertion expression is not an integral constant expression". GCC 16.2.0: rejected, "non-constant
// condition for static assertion" ("'__builtin_bit_cast' is not a constant expression because 'const U' is a union type"). Neither shows the byte.
#include <bit>
struct E { };
union U { E e; int i; };
constexpr unsigned char f() { U u{}; u.i = 1; u.e = E(); struct B { unsigned char b[4]; }; return std::bit_cast<B>(u).b[0]; }
static_assert(f() == 1);
int main() { }
