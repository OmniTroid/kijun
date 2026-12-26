// expect: exit 0
// [basic.lookup.argdep]/6: the associated namespaces can include those ordinary lookup considers
// (its example, with a function declaration at block scope in place of extern)
namespace NS {
  class T { };
  int f(T) { return 1; }
  int g(T, int) { return 2; }
}
NS::T parm;
int g(NS::T, float) { return 3; }
int main() {
  if (f(parm) != 1) return 1;
  int g(NS::T, float);
  if (g(parm, 1) != 3) return 2;
  return 0;
}
