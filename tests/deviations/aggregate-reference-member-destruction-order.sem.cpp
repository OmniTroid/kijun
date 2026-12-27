// expect: exit 0
// [class.temporary]/11, [basic.start.term]/4's example: the temporary a block variable's reference member binds,
// created during the variable's initialization, is destroyed after the variable (MODEL.md 14 [I]; S44)
int t = 0;
struct M { int v; ~M() { t = t * 10 + v; } };
struct T { const M& m; ~T() { t = t * 10 + 9; } };
int main() {
  { T x{M{1}}; }
  return t == 91 ? 0 : 1;
}
