// expect: exit 0
// [namespace.udecl]/11: B::f(int), considered as a member of D, corresponds to D::f(int), so the set
// using B::f names leaves it out; B::f(char) stays and overloads D::f(int)
struct B {
  int f(int) { return 1; }
  int f(char) { return 2; }
};
struct D : B {
  using B::f;
  int f(int) { return 3; }
};
int main() {
  D d;
  if (d.f(0) != 3) return 1;
  if (d.f('a') != 2) return 2;
  if (d.B::f(0) != 1) return 3;
  return 0;
}
