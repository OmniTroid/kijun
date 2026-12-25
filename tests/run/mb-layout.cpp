// expect: exit 0
// Itanium C++ ABI 2.4 (policy, [class.derived.general]/5, [intro.object]/10): the bases in
// declaration order, each at the next offset aligned for it; empty bases at offset 0 unless a
// subobject of the same type is there ([intro.object]/10: distinct addresses); a base that is not
// POD for the purpose of layout lends its tail padding to what follows
struct E1 { };
struct E2 { };
struct I { int i; };
struct C { char k; };
struct S : E1, E2 { int i; };                 // both empty bases at 0
struct F : E1 { };
struct G : E1, F { };                         // F's E1 conflicts with G's E1 at 0: F at 1
struct H : E1 { E1 e; int i; };               // the member moves past the base of its type
struct P { int i; char c; P() : i(0), c(0) { } };   // not POD: tail padding at 5
struct T : P, C { };                          // C in P's tail padding
struct U : C, I { char d; };                  // I at 4, d at 8
struct V : I, E1, C { };                      // E1 at 0, C at 4
int main() {
  S s;
  if (sizeof(S) != 4 || (void*)static_cast<E1*>(&s) != (void*)&s || (void*)static_cast<E2*>(&s) != (void*)&s) return 1;
  if ((void*)&s.i != (void*)&s) return 2;
  G g;
  if (sizeof(G) != 2 || (void*)static_cast<F*>(&g) == (void*)&g) return 3;
  H h;
  if (sizeof(H) != 8 || (void*)&h.e == (void*)&h) return 4;
  T t;
  if (sizeof(T) != 8 || (void*)&t.k != (void*)(&t.c + 1)) return 5;
  U u;
  if (sizeof(U) != 12 || (void*)&u.i == (void*)&u || (void*)&u.d != (void*)(&u.i + 1)) return 6;
  V v;
  if (sizeof(V) != 8 || (void*)static_cast<E1*>(&v) != (void*)&v || (void*)&v.k != (void*)(&v.i + 1)) return 7;
  return 0;
}
