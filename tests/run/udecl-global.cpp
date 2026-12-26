// expect: exit 0
// [namespace.udecl]/1: `using ::x;` names a declaration of the global namespace ([expr.prim.id.qual]/4,
// [namespace.qual]/1), in a namespace and at block scope, where it hides the outer x
int x = 7;
int f(int) { return 3; }
namespace N {
  int x = 1;
  using ::f;
  int g() { return f(0); }
}
int main() {
  int x = 2;
  {
    using ::x;
    if (x != 7) return 1;
  }
  if (x != 2) return 2;
  return N::g() == 3 && N::f(1) == 3 ? 0 : 3;
}
