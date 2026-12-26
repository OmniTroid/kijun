// expect: exit 0
// [stmt.dcl]/3: "the first time control passes through its declaration": a jump past it ([stmt.dcl]/2
// concerns variables with automatic storage duration only) and a return before it leave it
// uninitialized, and the pass that reaches it initializes it, its constructor reading a constructed
// object ([class.cdtor]/1: before, it is unconstructed, MODEL.md 9.1); a member function's block variable,
// initialized from `this` on the first call.
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('0' + v); } int get() const { return v; } };
S base(4);
int pick(int i) {
  switch (i) {
    case 0: { static S s(base.get() + 1); return s.get(); }
    default: break;
  }
  return 0;
}
int late(bool go) {
  if (!go) return 0;
  static S t(base.get() + 2);
  return t.get();
}
struct M { int m; int first() { static int seen = m; return seen; } };
int main() {
  int r = pick(1);
  r += late(false);
  r += pick(0);
  r += pick(0);
  r += late(true);
  r += late(true);
  M a{7}, b{8};
  r += a.first();
  r += b.first();
  putchar('\n');
  return r - 5 - 5 - 6 - 6 - 7 - 7;
}
