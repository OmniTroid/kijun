// expect: ill-formed
// [namespace.udir]/4, example: in f4 neither i is visible: no using-directive is active there
// ([basic.lookup.unqual]/1), and lookup finds nothing ([basic.lookup.general]/1)
namespace A {
  int i;
  namespace B {
    namespace C {
      int i;
    }
    using namespace A::B::C;
  }
}
void f4() {
  i = 5;
}
int main() { return 0; }
