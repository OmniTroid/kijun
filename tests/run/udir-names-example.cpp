// expect: exit 0
// [namespace.udir]/7, example (made to run, without the ill-formed X(1)): g names one entity, the
// function with C language linkage that A and B both declare ([dcl.link]/7), so it is not ambiguous;
// h is an overload set (`extern "C++"` left out: other linkage-specifications than "C" are not in the
// reference yet), A::h and B::h, and overload resolution selects A::h
namespace A {
  class X { };
  extern "C"   int g();
  int h();
}
namespace B {
  void X(int);
  extern "C"   int g();
  int h(int);
}
using namespace A;
using namespace B;
extern "C" int g() { return 3; }
int A::h() { return 4; }
int B::h(int) { return 5; }
int main() {
  if (g() != 3) return 1;
  if (h() != 4) return 2;
  if (h(1) != 5) return 3;
  return 0;
}
