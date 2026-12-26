// expect: exit 0
// [namespace.udir]/3: during unqualified lookup N's members appear in O, the nearest enclosing
// namespace that contains both the using-directive and N, so N::x hides the global x in O
int x = 1;
namespace O {
  namespace N { int x = 2; }
  using namespace N;
  int f() { return x; }
}
int main() { return O::f() == 2 && x == 1 ? 0 : 1; }
