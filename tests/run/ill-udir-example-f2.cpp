// expect: ill-formed
// [namespace.udir]/4, example: in D::f2, i is B::C::i or A::i, both found by the unqualified search
// of A ([basic.lookup.unqual]/2), which do not denote one entity ([basic.lookup.general]/1)
namespace A {
  int i;
  namespace B {
    namespace C {
      int i;
    }
    using namespace A::B::C;
  }
  namespace D {
    using namespace B;
    using namespace C;
    void f2() {
      i = 5;
    }
  }
}
int main() { return 0; }
