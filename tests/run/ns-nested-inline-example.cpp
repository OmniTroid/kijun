// expect: exit 0
// [namespace.def.general]/8, example (made to run): namespace A::inline B::C is namespace A { inline
// namespace B { namespace C { } } }, so C is a member of B and, B being inline, used as a member of A
// (/6): A::C::i and A::B::C::i are one variable
namespace A::inline B::C {
  int i = 3;
}
int main() {
  A::C::i++;
  return A::B::C::i == 4 ? 0 : 1;
}
