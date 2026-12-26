// expect: exit 0
// [namespace.udecl]/10, [basic.lookup.general]/1: two using-declarations that name the same variable
// do not conflict (the declarations they name are one), and the lookup finds one entity
namespace N { int x = 3; int f() { return 4; } }
using N::x;
using N::x;
int main() {
  using N::f;
  using N::f, N::x;
  return x + f() == 7 ? 0 : 1;
}
