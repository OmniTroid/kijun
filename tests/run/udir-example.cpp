// expect: exit 0
// [namespace.udir]/4, example (made to run): C::i is visible in B through the using-directive and
// hides A::i in f1 ([namespace.udir]/3: as if declared in the nearest enclosing namespace that
// contains both the directive and C, which is B); f3 uses A::i; the lookup of C in D's second
// directive finds B::C through D's first ([basic.lookup.unqual]/2)
namespace A {
  int i = 1;
  namespace B {
    namespace C {
      int i = 2;
    }
    using namespace A::B::C;
    void f1() {
      i = 5;
    }
  }
  namespace D {
    using namespace B;
    using namespace C;
    int g() { return 4; }
  }
  void f3() {
    i = 7;
  }
}
int main() {
  A::B::f1();
  A::f3();
  if (A::B::C::i != 5) return 1;
  if (A::i != 7) return 2;
  if (A::D::g() != 4) return 3;
  return 0;
}
