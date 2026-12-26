// expect: exit 0
// [namespace.udecl]/1 with [namespace.alias]/4: a nested-name-specifier naming a namespace alias
// denotes its namespace
namespace N { namespace P { int x = 5; int f() { return 6; } } }
namespace Q = N::P;
using Q::x;
int main() {
  namespace R = N;
  using R::P::f;
  return x + f() == 11 ? 0 : 1;
}
