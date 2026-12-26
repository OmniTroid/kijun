// expect: exit 0
// [namespace.qual]/4, example (made to run, without C::y): C::x finds A::x, the variable: the class x
// of the same search of A is discarded ([basic.lookup.general]/4)
namespace A {
  struct x { };
  int x = 5;
  int y;
}
namespace B {
  struct y { };
}
namespace C {
  using namespace A;
  using namespace B;
  int i = C::x;
}
int main() { return C::i == 5 ? 0 : 1; }
