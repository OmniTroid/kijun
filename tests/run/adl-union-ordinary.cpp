// expect: exit 0
// [basic.lookup.argdep]/1, /4: the functions argument-dependent lookup finds are added to those
// ordinary lookup finds, and overload resolution chooses among all of them ([over.call.func]/3)
namespace N {
  struct S { };
  int f(S, int) { return 1; }
  int g(S) { return 3; }
}
int f(N::S, double) { return 2; }
int g(int) { return 4; }
int main() {
  N::S s;
  if (f(s, 1) != 1) return 1;
  if (f(s, 1.0) != 2) return 2;
  if (g(s) != 3) return 3;
  if (g(0) != 4) return 4;
  return 0;
}
