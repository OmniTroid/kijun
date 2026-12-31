// expect: exit 0
// [dcl.align]/2 to /4 (S77): `alignas(T)` is `alignas(alignof(T))`, a reference type's the referenced type's and an array type's
// its element type's ([expr.alignof]/3); the strictest nonzero alignment of several; `alignas(0)` alone has no effect; the
// constant-expression an integral constant expression, constexpr functions and enumerators included (several on a class-head: catalogue
// `alignas-class-head-strictest`, GCC takes the last)
constexpr int al(int n) { return n * 2; }
enum E { eight = 8 };
struct alignas(double) A { char c; };
struct B { alignas(4) alignas(16) alignas(8) char c; };
struct alignas(0) C { int i; };
struct D { alignas(0) alignas(2) char c; };
struct alignas(al(8)) F { char c; };
struct alignas(eight) G { char c; };
struct alignas(A) H { char c; };
struct alignas(int&) I { char c; };
struct J { alignas(long) char c; alignas(true) char d; };
struct K { alignas(sizeof(int)) char c; };
static_assert(alignof(A) == alignof(double) && sizeof(A) == sizeof(double));
static_assert(alignof(B) == 16 && sizeof(B) == 16);
static_assert(alignof(C) == 4 && sizeof(C) == 4);
static_assert(alignof(D) == 2 && sizeof(D) == 2);
static_assert(alignof(F) == 16 && alignof(G) == 8 && alignof(H) == alignof(double) && alignof(I) == alignof(int));
static_assert(alignof(J) == alignof(long) && sizeof(J) == alignof(long));
static_assert(alignof(K) == 4 && sizeof(K) == 4);
int main() { return sizeof(B) + alignof(F) - 32; }
