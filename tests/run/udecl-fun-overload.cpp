// expect: exit 0
// [namespace.udecl]/10, [basic.scope.scope]/4: functions with different parameter-type-lists do not
// correspond, so N::f(int), named by a using-declaration, and ::f(double), declared after it in the
// same scope, are an overload set, before it as well
namespace N { int f(int) { return 1; } int g(int) { return 3; } }
using N::f;
int f(double) { return 2; }
int g(double) { return 4; }
using N::g;
int main() {
  return f(1) * 1000 + f(1.5) * 100 + g(1) * 10 + g(1.5) == 1234 ? 0 : 1;
}
