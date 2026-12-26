// expect: exit 0
// [namespace.unnamed]/1, example (made to run, without the ambiguous i++ in h): each
// unnamed-namespace-definition is a namespace unique to the translation unit, nominated by a
// using-directive in its enclosing namespace: f increments unique::i, g A::unique::i, and h
// A::unique::i by A::i and A::unique::j by j through the directive for A; geti reads unique::i before
// that directive (after it, unqualified i and ::i are ambiguous: both unique::i and A::unique::i)
namespace { int i = 1; }
void f() { i++; }
int geti() { return i; }
namespace A {
  namespace {
    int i = 10;
    int j = 20;
  }
  void g() { i++; }
}
using namespace A;
void h() {
  A::i++;
  j++;
}
int main() {
  f();
  A::g();
  h();
  if (geti() != 2) return 1;
  if (A::i != 12) return 2;
  if (A::j != 21) return 3;
  return 0;
}
