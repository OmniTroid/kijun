// expect: exit 0
// [class.temporary]/6, [dcl.init.aggr]/5: a reference member initialized by a designated initializer bound to a
// temporary persists with the variable (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T2 { int k; const M& m; };
int main() {
  {
    T2 t{.k = 1, .m = M{2}};
    T2 u{.m = M{3}};
    putchar('|');
    if (t.m.v != 2 || u.k != 0 || u.m.v != 3) return 1;
  }
  putchar('\n');
  return 0;
}
