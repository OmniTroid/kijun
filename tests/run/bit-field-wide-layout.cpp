// expect: exit 0
// [class.bit]/1 (S82): a bit-field wider than its type is well-formed, its extra bits padding bits; its allocation is
// implementation-defined: the Itanium C++ ABI 2.4 II's case sizeof(T)*8 < n, at the next boundary of the alignment of T', the
// largest integral type whose size in bits is at most the width, which the class gets, named or not (MODEL.md 10's S82 [D]); as
// Clang 21 and GCC 16 lay them out on x86-64 Linux and Clang on arm64 Darwin. A class with one is POD for the purpose of layout
// as Clang and GCC take it (a derived class's members after its size, not in its tail padding)
enum class EU : unsigned char { a = 1 };
#define L(N, DECL) struct N { DECL; char z; }; struct N##E : N { char d; }; \
  union N##U { N s; N##E e; char b[64]; };
L(A1, char c : 9)
L(A2, unsigned char c : 12)
L(A3, short s : 20)
L(A4, int x : 40)
L(A5, int x : 64)
L(A6, int x : 65)
L(A7, long l : 70)
L(A9, long l : 127)
L(B1, bool b : 4)
L(B2, bool b : 9)
L(C1, EU e : 12)
L(D1, char a; int : 40; char b)
L(D2, char a : 3; int x : 40)
L(D3, int x : 40; int y : 5)
L(D4, char a : 3; char c : 9; char d : 2)
L(D5, char a; long l : 100)
L(D7, char a; int : 100)
L(D8, int : 100)
L(D9, short s : 17; short t : 3)
L(D10, char c : 16; char d : 8)
L(D11, char c : 17)
static_assert(sizeof(A1) == 3 && alignof(A1) == 1 && sizeof(A1E) == 4);
static_assert(sizeof(A2) == 3 && alignof(A2) == 1 && sizeof(A2E) == 4);
static_assert(sizeof(A3) == 4 && alignof(A3) == 2 && sizeof(A3E) == 6);
static_assert(sizeof(A4) == 8 && alignof(A4) == 4 && sizeof(A4E) == 12);
static_assert(sizeof(A5) == 16 && alignof(A5) == 8 && sizeof(A5E) == 24);
static_assert(sizeof(A6) == 16 && alignof(A6) == 8 && sizeof(A6E) == 24);
static_assert(sizeof(A7) == 16 && alignof(A7) == 8 && sizeof(A7E) == 24);
static_assert(sizeof(A9) == 24 && alignof(A9) == 8 && sizeof(A9E) == 32);
static_assert(sizeof(B1) == 2 && alignof(B1) == 1 && sizeof(B1E) == 3);
static_assert(sizeof(B2) == 3 && alignof(B2) == 1 && sizeof(B2E) == 4);
static_assert(sizeof(C1) == 3 && alignof(C1) == 1 && sizeof(C1E) == 4);
static_assert(sizeof(D1) == 12 && alignof(D1) == 4 && sizeof(D1E) == 16);
static_assert(sizeof(D2) == 12 && alignof(D2) == 4 && sizeof(D2E) == 16);
static_assert(sizeof(D3) == 8 && alignof(D3) == 4 && sizeof(D3E) == 12);
static_assert(sizeof(D4) == 4 && alignof(D4) == 1 && sizeof(D4E) == 5);
static_assert(sizeof(D5) == 24 && alignof(D5) == 8 && sizeof(D5E) == 32);
static_assert(sizeof(D7) == 24 && alignof(D7) == 8 && sizeof(D7E) == 32);
static_assert(sizeof(D8) == 16 && alignof(D8) == 8 && sizeof(D8E) == 24);
static_assert(sizeof(D9) == 4 && alignof(D9) == 2 && sizeof(D9E) == 6);
static_assert(sizeof(D10) == 4 && alignof(D10) == 2 && sizeof(D10E) == 6);
static_assert(sizeof(D11) == 4 && alignof(D11) == 2 && sizeof(D11E) == 6);
struct alignas(16) G { int x : 40; char c; };
union U1 { int x : 40; char c; };
union U2 { char c : 20; };
union U4 { int : 40; char c; };
struct BB { char c; int x : 40; }; struct DD : BB { char d; }; union DU { DD s; char b[64]; };
static_assert(sizeof(G) == 16 && alignof(G) == 16);
static_assert(sizeof(U1) == 8 && alignof(U1) == 4 && sizeof(U2) == 4 && alignof(U2) == 2 && sizeof(U4) == 8 && alignof(U4) == 4);
static_assert(sizeof(BB) == 12 && sizeof(DD) == 16);
// the offset of the char after the bit-fields, and of a derived class's member
#define O(N, Z, D) { N##U u{}; if (static_cast<void*>(&u.s.z) != static_cast<void*>(&u.b[Z])) r += 1; \
  if (static_cast<void*>(&u.e.d) != static_cast<void*>(&u.b[D])) r += 2; }
int main() {
  int r = 0;
  O(A1, 2, 3) O(A2, 2, 3) O(A3, 3, 4) O(A4, 5, 8) O(A5, 8, 16) O(A6, 9, 16) O(A7, 9, 16) O(A9, 16, 24)
  O(B1, 1, 2) O(B2, 2, 3) O(C1, 2, 3) O(D1, 10, 12) O(D2, 9, 12) O(D3, 6, 8) O(D4, 3, 4) O(D5, 21, 24) O(D7, 21, 24)
  O(D8, 13, 16) O(D9, 3, 4) O(D10, 3, 4) O(D11, 3, 4)
  { DU u{}; if (static_cast<void*>(&u.s.d) != static_cast<void*>(&u.b[12])) r += 4; }
  return r;
}
