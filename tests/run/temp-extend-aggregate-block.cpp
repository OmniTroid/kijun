// expect: exit 0
// [class.temporary]/6, /11, [dcl.init.aggr]/5: a reference member of an aggregate variable bound to a temporary: the
// temporary persists for the lifetime of the reference, the variable's, and is destroyed with it, after the objects of
// the block declared later and before those declared earlier (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int main() {
  {
    M a{5};
    T0 t{M{1}};
    M b{6};
    T0 u = {M{2}};
    putchar('|');
    if (t.m.v != 1 || u.m.v != 2) return 1;
  }
  putchar('\n');
  return 0;
}
