// expect: exit 0
// [class.temporary]/6, [dcl.init.aggr]/5: a member copy-initialized from an aggregate prvalue whose reference member
// binds a temporary: the temporary persists for the lifetime of the enclosing variable (S44)
int t = 0;
struct M { int v; ~M() { t = t * 10 + v; } };
struct T { const M& m; };
struct U { T t; int k; };
int main() {
  int x;
  { U u{T{M{1}}, 2}; x = t; }
  return x == 0 && t == 1 ? 0 : 1;
}
