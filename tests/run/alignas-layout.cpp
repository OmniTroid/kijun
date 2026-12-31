// expect: exit 0
// [dcl.align]/1, /4, [basic.align], Itanium C++ ABI 2.4 with alignas as Clang and GCC apply it (S77): sizes and alignments
struct alignas(8) E {};
struct DE : E { int x; };
struct alignas(16) A { A() {} char c; };
struct BA : A { char d; };
struct alignas(16) Ap { char c; };
struct BAp : Ap { char d; };
struct M { alignas(8) char c; char d; };
struct NM : M { char e; };
struct Mn { Mn() {} alignas(8) char c; char d; };
struct NMn : Mn { char e; };
struct alignas(32) V { int v; };
struct DV : virtual V { char c; };
union alignas(16) U { char c; };
union U2 { alignas(8) char c; int i; };
struct AU { union { alignas(16) char c; }; char d; };
struct alignas(4) S4 { char c[3]; };
struct Arr { S4 a[2]; char z; };
struct Q { char a; alignas(4) char b; char c; };
struct V2 { char c; };
struct alignas(16) VB : virtual V2 { char d; };
struct VBD : VB { char e; };
static_assert(sizeof(E) == 8 && alignof(E) == 8);
static_assert(sizeof(DE) == 8 && alignof(DE) == 8);
static_assert(sizeof(A) == 16 && alignof(A) == 16 && sizeof(BA) == 16);
static_assert(sizeof(Ap) == 16 && sizeof(BAp) == 32);
static_assert(sizeof(M) == 8 && alignof(M) == 8 && sizeof(NM) == 16);
static_assert(sizeof(Mn) == 8 && sizeof(NMn) == 8);
static_assert(sizeof(V) == 32 && alignof(V) == 32 && sizeof(DV) == 64 && alignof(DV) == 32);
static_assert(sizeof(U) == 16 && alignof(U) == 16 && sizeof(U2) == 8 && alignof(U2) == 8);
static_assert(sizeof(AU) == 32 && alignof(AU) == 16);
static_assert(sizeof(S4) == 4 && sizeof(Arr) == 12 && alignof(Arr) == 4);
static_assert(sizeof(Q) == 8 && alignof(Q) == 4);
static_assert(sizeof(VB) == 16 && alignof(VB) == 16 && sizeof(VBD) == 16);
int main() {
  // members in the tail padding of a base class that is not POD for the purpose of layout, and after an over-aligned one
  BA ba; NMn nmn; Q q; VBD vbd;
  int r = 0;
  if (&ba.c + 1 != &ba.d) r += 1;
  if (&nmn.d + 1 != &nmn.e) r += 2;
  if (&q.b + 1 != &q.c) r += 4;
  if (&vbd.d + 1 != &vbd.e) r += 8;
  return r;
}
