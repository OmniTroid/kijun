// expect: exit 0
// [dcl.typedef]/4, [dcl.spec.general]/1, [dcl.type.general]/2: a class or an enumeration defined after
// `const` in a typedef declaration, `const` and `typedef` in either order before the specifier or after it
// (`typedef struct { } const T;`, `struct { } const typedef T;`, `struct { } typedef const T;`), at
// namespace, block and class scope, named or unnamed; the declarators are of type `const C`, so none is a
// typedef name for linkage purposes and [dcl.typedef]/5 does not apply (member functions, default member
// initializers); `typedef struct { } const *P, T;` neither (`T` is `const C`)
typedef const struct { int a; } CT;
typedef const struct S { int a; } CS, *PCS;
typedef struct { int a; } const CT2;
const typedef struct { int a; } CT3;
struct { int a; } const typedef CT4;
struct { int a; } typedef const CT5;
typedef const enum { e0, e1 } CE;
const typedef enum F { f0, f1, f2 } CF;
typedef const struct { int a; int get() const { return a; } int b = 2; } CT6;
typedef struct { int a; int get() const { return a; } } const *P7, T7;
struct X { typedef const struct { int c; } M; M m; typedef const enum { x0, x1 } ME; };
int main() {
  typedef const struct { int l; } L;
  const typedef union { int u; float v; } LU;
  CT t{1};
  CS s{2};
  PCS ps = &s;
  S plain{3};
  plain.a = 4;
  CT2 t2{1};
  CT3 t3{1};
  CT4 t4{1};
  CT5 t5{1};
  CE ce = e1;
  CF cf = f2;
  CT6 t6{3};
  T7 t7{4};
  P7 p7 = &t7;
  X x{{5}};
  X::ME me = X::x1;
  L l{1};
  LU lu{2};
  return t.a + ps->a + plain.a + t2.a + t3.a + t4.a + t5.a + ce + cf + t6.get() + t6.b + p7->get() + x.m.c + me + l.l + lu.u - 32;
}
