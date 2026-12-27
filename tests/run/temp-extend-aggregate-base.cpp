// expect: exit 0
// [class.temporary]/6, [dcl.init.aggr]/5: the reference member of a base class subobject of an aggregate bound to a
// temporary persists with the variable (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct D : T0 { int k; };
int main() {
  {
    D d{{M{1}}, 2};
    putchar('|');
    if (d.m.v != 1 || d.k != 2) return 1;
  }
  putchar('\n');
  return 0;
}
