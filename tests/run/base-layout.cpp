// expect: exit 255
// [class.derived.general]/5, [intro.object]/10: [I] the base class subobject is at offset 0; an
// empty base takes no space; a base that is not POD for the purpose of layout lends its tail
// padding to the derived class's members; two subobjects of one empty class are not at one address
struct A { int i; char c; };                  // POD: its tail padding is not reused
struct DA : A { char d; };
struct P { int i; char c; P() {} };           // a user-provided constructor: not POD
struct DP : P { char d; DP() {} };
struct E {};
struct DE : E { int x; };                     // empty base: no space
struct DEE : E { E e; int x; };               // e cannot be at the address of the base
struct E2 : E {};
struct DE2 : E2 { E e; };
struct M { E e; };
struct DM : E { M m; };
struct F : E { int x; };
struct DF : F { E e; };
struct G : DA { short s; };                   // DA has a base: not POD
int main() {
  int r = 0;
  if (sizeof(DA) == 12 && sizeof(DP) == 8) r += 1;
  if (sizeof(DE) == 4 && sizeof(E) == 1 && sizeof(DEE) == 8) r += 2;
  if (sizeof(DE2) == 2 && sizeof(DM) == 2 && sizeof(DF) == 8 && sizeof(G) == 12) r += 4;
  DE de;
  if ((void*)&de == (void*)&de.x) r += 8;
  DEE dee;
  if ((void*)&dee.e != (void*)&dee && (void*)(&dee.e + 1) != (void*)&dee.x) r += 16;
  DP dp;
  if ((void*)&dp.d == (void*)(&dp.c + 1)) r += 32;      // in the tail padding of P
  DA da;
  if ((void*)&da.d != (void*)(&da.c + 1)) r += 64;      // after the padding of A
  G g;
  if (alignof(G) == 4 && (void*)&g == (void*)&g.i) r += 128;
  return r;
}
