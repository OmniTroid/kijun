// expect: ill-formed
// [namespace.udir]/7, example: X(1) finds the class A::X and the function B::X in two namespaces;
// a class is not hidden by a function of another namespace ([basic.lookup.general]/4 discards only
// within one search), and they are not one entity ([basic.lookup.general]/1)
namespace A {
  class X { };
}
namespace B {
  void X(int) { }
}
using namespace A;
using namespace B;
int main() {
  X(1);
  return 0;
}
