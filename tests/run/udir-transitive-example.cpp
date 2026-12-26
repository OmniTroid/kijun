// expect: exit 0
// [namespace.udir]/5, second example (made to run, without the ambiguous l): in D, B::i hides A::i
// (A's members appear in the global namespace, the nearest that contains D and A); in C, B::i hides
// A::i and D::j hides B::j (D's members appear in C)
namespace A {
  int i = 1;
}
namespace B {
  int i = 2;
  int j = 3;
  namespace C {
    namespace D {
      using namespace A;
      int j = 4;
      int k = 5;
      int a = i;
    }
    using namespace D;
    int k = 89;
    int m = i;
    int n = j;
  }
}
int main() {
  if (B::C::D::a != 2) return 1;
  if (B::C::m != 2) return 2;
  if (B::C::n != 4) return 3;
  if (B::C::k != 89) return 4;
  return 0;
}
