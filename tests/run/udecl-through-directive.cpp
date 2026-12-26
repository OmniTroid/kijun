// expect: exit 0
// [namespace.qual]/1: qualified lookup for the using-declarator N::x finds nothing in N and so the
// declaration of M, which a using-directive in N nominates; the using-declarator names it
namespace M { int x = 5; int f() { return 6; } }
namespace N { using namespace M; }
using N::x;
int main() {
  using N::f;
  return x + f() == 11 ? 0 : 1;
}
