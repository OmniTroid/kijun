// expect: ill-formed
// [namespace.udir]/8, example: f(1) is ambiguous, D::f(int) or E::f(int): neither is excluded because
// the other has the same signature ([over.match.best.general]/3)
namespace D {
  void f(char) { }
}
using namespace D;
namespace E {
  void f(int) { }
}
namespace D {
  using namespace E;
  void f(int) { }
}
int main() {
  f(1);
  return 0;
}
