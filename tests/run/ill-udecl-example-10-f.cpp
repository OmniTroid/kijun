// expect: ill-formed
// [namespace.udecl]/10, example: B::f(int) and A::f(int), named by two using-declarations, are both
// functions, so they do not conflict, but overload resolution cannot distinguish them ([over.match.best])
namespace A { int f(int) { return 1; } }
namespace B { void f(int) { } void f(double) { } }
void func() {
  void f(char);
  using B::f;
  using A::f;
  f(1);                                 // error: ambiguous
}
int main() { func(); return 0; }
