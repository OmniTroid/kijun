// expect: ill-formed
// [namespace.qual]/4, example: C::y is ambiguous, A::y or B::y: a class is not discarded because of a
// declaration found in another search (the note)
namespace A {
  int y;
}
namespace B {
  struct y { };
}
namespace C {
  using namespace A;
  using namespace B;
  int j = C::y;
}
int main() { return 0; }
