// expect: exit 0
// [namespace.udecl]/1: a using-declarator names the overload set qualified lookup finds; at namespace
// scope and at block scope a call selects among them by overload resolution ([over.match.best])
namespace N {
  int f(int) { return 1; }
  int f(char) { return 2; }
  int f(double) { return 3; }
}
using N::f;
int g() {
  using N::f;
  return f(1.0) * 100 + f('c') * 10 + f(7);
}
int main() {
  if (f(1) != 1 || f('a') != 2 || f(2.5) != 3) return 1;
  if (g() != 321) return 2;
  return 0;
}
