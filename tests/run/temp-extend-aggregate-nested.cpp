// expect: exit 0
// [class.temporary]/6, [dcl.init.aggr]/5, /15: a reference member of a member aggregate, braced or by brace elision,
// bound to a temporary: it persists with the variable (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct U { T0 t; int k; };
int main() {
  {
    U u{{M{1}}, 2};
    U w{M{3}, 4};
    putchar('|');
    if (u.t.m.v != 1 || u.k != 2 || w.t.m.v != 3 || w.k != 4) return 1;
  }
  putchar('\n');
  return 0;
}
