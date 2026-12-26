// expect: exit 0
// [namespace.qual]/1, example (made to run, without AB::x++ and AB::i++): g is declared in AB itself;
// f is not, so A and B are searched and Y is not: overload resolution among A::f(int) and B::f(char);
// h is declared in neither AB, A nor B, so Y and Z are searched: Z::h(double) is chosen for 16.8
int x;
namespace Y {
  int f(float) { return 1; }
  int h(int) { return 2; }
}
namespace Z {
  int h(double) { return 3; }
}
namespace A {
  using namespace Y;
  int f(int) { return 4; }
  int g(int) { return 5; }
  int i;
}
namespace B {
  using namespace Z;
  int f(char) { return 6; }
  int i;
}
namespace AB {
  using namespace A;
  using namespace B;
  int g() { return 7; }
}
int main() {
  if (AB::g() != 7) return 1;
  if (AB::f(1) != 4) return 2;
  if (AB::f('c') != 6) return 3;
  if (AB::h(16.8) != 3) return 4;
  return 0;
}
