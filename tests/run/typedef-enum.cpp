// expect: exit 0
// [dcl.typedef]/4, [dcl.enum]/12: enumerations defined in typedef declarations: unnamed ones, which have
// the typedef name for linkage purposes and not an enumerator as one, with and without a fixed underlying
// type and enumerators, and named ones, scoped included; at namespace, class and block scope; their
// unscoped enumerators bound in the enclosing scope, and the typedef-names used as types
typedef enum { a0, a1, a2 } E;
typedef enum : long { b0 = 5 } EL, *PEL;
typedef enum { } E0;
typedef enum F { f0, f1 } TF;
typedef enum class G { g0, g1 } TG;
enum : int { } typedef ER;
struct S {
  typedef enum { s0, s1 } SE;
  SE se;
};
int use(E e) { return e; }
int main() {
  E e = a2;
  EL el = b0;
  PEL pel = &el;
  E0 z{};
  TF tf = f1;
  F f = tf;
  TG tg = TG::g1;
  ER er{};
  S s{S::s1};
  typedef enum { l0, l1, l2, l3 } LE;
  LE le = l3;
  if (use(e) + *pel + (int)z + f + (int)tg + (int)er + s.se + le != 2 + 5 + 0 + 1 + 1 + 0 + 1 + 3) return 1;
  if (sizeof(EL) != sizeof(long) || sizeof(E0) != sizeof(int)) return 2;
  return 0;
}
