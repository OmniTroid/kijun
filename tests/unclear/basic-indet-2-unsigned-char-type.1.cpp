// [basic.indet]/2, [basic.fundamental]/7: is char an "unsigned ordinary character type" when its underlying type is unsigned
// char? std::bit_cast's [bit.cast]/2 uses the same phrase, so a padding byte cast to char shows each compiler's reading.
// clang++ -std=c++2c -pedantic-errors -fsyntax-only basic-indet-2-unsigned-char-type.1.cpp      (Clang 21.1.8)
//   rejected: "note: indeterminate value can only initialize an object of type 'unsigned char' or 'std::byte'; 'char' is invalid"
// clang++ ... -funsigned-char: accepted
// g++ -std=c++2c -pedantic-errors -fsyntax-only (GCC 16.2.0), with or without -funsigned-char:
//   rejected: "error: '__builtin_bit_cast' accessing uninitialized byte at offset 1"
struct P { char a; short b; };
struct Q { char c[4]; };
constexpr int f() { Q q = __builtin_bit_cast(Q, P{1, 2}); (void)q; return 1; }
static_assert(f() == 1);
int main() { return 0; }
