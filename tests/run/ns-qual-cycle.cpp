// expect: exit 0
// [namespace.qual]/3, example (made to run): each namespace is searched at most once, so the cycle of
// using-directives between A and B ends: A::a and B::b directly, B::a and A::b through the other
namespace B {
  int b = 1;
}
namespace A {
  using namespace B;
  int a = 2;
}
namespace B {
  using namespace A;
}
int main() {
  A::a++;
  B::a++;
  A::b++;
  B::b++;
  if (A::a != 4) return 1;
  if (B::b != 3) return 2;
  return 0;
}
