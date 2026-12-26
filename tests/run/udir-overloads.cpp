// expect: exit 0
// [namespace.udir]/8, [over.match.funcs]: functions found through two using-directives and in the
// global namespace form one overload set; overload resolution selects among them
int f(int) { return 1; }
namespace A { int f(double) { return 2; } }
namespace B { int f(char) { return 3; } }
using namespace A;
using namespace B;
int main() {
  if (f(1) != 1) return 1;
  if (f(1.0) != 2) return 2;
  if (f('c') != 3) return 3;
  return 0;
}
