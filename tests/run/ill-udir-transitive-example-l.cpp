// expect: ill-formed
// [namespace.udir]/5, second example: int l = k is ambiguous, C::k or D::k: D's members appear in C,
// the nearest enclosing namespace that contains the directive and D ([basic.lookup.unqual]/2)
namespace A {
  int i;
}
namespace B {
  int i;
  int j;
  namespace C {
    namespace D {
      using namespace A;
      int j;
      int k;
      int a = i;
    }
    using namespace D;
    int k = 89;
    int l = k;
  }
}
int main() { return 0; }
