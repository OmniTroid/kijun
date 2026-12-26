// expect: exit 0
// [namespace.udir]/8, example (made to run, without the ambiguous d1++ and f(1)): ::d1 and D::d1 by
// qualified names, D::d2 and E::e through the directives (E's through D's, transitively), and
// f('a') selects D::f(char) among D::f(char), D::f(int) and E::f(int)
namespace D {
  int d1 = 1;
  int f(char) { return 1; }
}
using namespace D;
int d1 = 10;
namespace E {
  int e = 20;
  int f(int) { return 2; }
}
namespace D {
  int d2 = 30;
  using namespace E;
  int f(int) { return 3; }
}
int main() {
  ::d1++;
  D::d1++;
  d2++;
  e++;
  if (::d1 != 11 || D::d1 != 2 || D::d2 != 31 || E::e != 21) return 1;
  if (f('a') != 1) return 2;
  return 0;
}
