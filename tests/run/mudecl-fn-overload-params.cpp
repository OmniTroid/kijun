// expect: exit 0
// [namespace.udecl]/11, /12: a function of D with a different parameter list hides nothing, and overload
// resolution chooses among both classes' functions by the arguments
struct B {
  int f(int) { return 1; }
  int f(int, int) { return 2; }
};
struct D : B {
  using B::f;
  int f(double) { return 3; }
  int f() { return 4; }
};
int main() {
  D d;
  if (d.f(1) != 1 || d.f(1, 2) != 2 || d.f(1.5) != 3 || d.f() != 4) return 1;
  return 0;
}
