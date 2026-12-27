// expect: exit 0
// [class.temporary]/6, its second note, recursively: a reference member bound to an aggregate temporary whose own
// reference member binds a temporary, from a prvalue or by [dcl.init.list]/3.10; and a reference bound to a member of
// an aggregate temporary, to a base class subobject of one and through a static_cast (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct W { const T0& w; };
struct U { T0 t; };
struct D : T0 { int k; };
int main() {
  {
    W x{T0{M{1}}};
    W y{{M{2}}};
    const T0& a = U{{M{3}}}.t;
    const T0& b = D{{M{4}}, 5};
    const T0& c = static_cast<const T0&>(T0{M{6}});
    putchar('|');
    if (x.w.m.v != 1 || y.w.m.v != 2 || a.m.v != 3 || b.m.v != 4 || c.m.v != 6) return 1;
  }
  putchar('\n');
  return 0;
}
