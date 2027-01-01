// [class.copy.ctor]/16, [basic.indet]/1, [bit.cast]/3 (S88): a copied union's object representation in a constant evaluation, read by
// std::bit_cast: the byte of `e` created over `u.i`'s 1 (S87), then copied into `v`.
// clang++ -std=c++2c -pedantic-errors FILE; g++ -std=c++2c -pedantic-errors FILE
// Clang 21.1.8: rejected, "static assertion expression is not an integral constant expression" (note: "bit_cast from a union type is not
// allowed in a constant expression"). GCC 16.2.0: rejected, "non-constant condition for static assertion" ("'__builtin_bit_cast' is not a
// constant expression because 'const U' is a union type"). Neither constant evaluator can show the byte; their run-time forms are
// tests/deviations/constexpr-union-copy-padding*.sem.cpp (Clang's constant values carry 0, GCC's the source's 1).
// kijun: std::bit_cast is outside the subset (<bit> not in the implementation's headers).
#include <bit>
struct E { };
union U { E e; int i; };
struct B { unsigned char c[4]; };
constexpr int f() { U u; u.i = 1; u.e = E(); U v = u; return std::bit_cast<B>(v).c[0]; }
static_assert(f() == 1);
int main() { }
