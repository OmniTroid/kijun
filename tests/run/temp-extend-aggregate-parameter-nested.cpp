// expect: exit 0
// [class.temporary]/6 and its second note: the reference members of a parameter's subobjects (a member aggregate,
// the elements of an array member, a base class), two reference members, and a reference member bound to an aggregate
// temporary whose own reference member binds a temporary (recursively); each destroyed in the reverse order of its
// construction just after the parameter
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct N { T0 t; int k; };
struct A { T0 a[2]; };
struct D : T0 { int k; };
struct T7 { const M& m; const M& n; };
struct U { const N& n; };
int f(N n) { putchar('f'); return n.t.m.v + n.k; }
int g(A x) { putchar('g'); return x.a[0].m.v + x.a[1].m.v; }
int h(D d) { putchar('h'); return d.m.v + d.k; }
int i(T7 t) { putchar('i'); return t.m.v + t.n.v; }
int j(U u) { putchar('j'); return u.n.t.m.v; }
int main() {
  int r = f(N{{M{1}}, 2});
  putchar('|');
  r += g(A{{{M{1}}, {M{2}}}});
  putchar('|');
  r += h(D{{M{3}}, 4});
  putchar('|');
  r += i(T7{M{1}, M{2}});
  putchar('|');
  r += j(U{N{{M{5}}, 0}});
  putchar('\n');
  return r - 21;
}
