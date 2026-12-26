// expect: exit 0
// [basic.link]/8, [basic.scope.scope]/4: functions of one name in two namespaces have different
// target scopes and do not overload each other: lookup finds the innermost
namespace A { int f(int) { return 1; } }
namespace B {
  int f(double) { return 2; }
  int g() { return f(3); }      // B::f(double): A::f is not found
}
int f(char) { return 3; }
namespace C { int f(long) { return 4; } int h() { return f('c'); } }
int main() {
  if (B::g() != 2) return 1;
  if (C::h() != 4) return 2;
  if (A::f(1) != 1 || f('a') != 3) return 3;
  return 0;
}
