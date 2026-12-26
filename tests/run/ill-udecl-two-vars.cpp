// expect: ill-formed
// [namespace.udecl]/10: A::x and B::x, named by two using-declarations that inhabit one scope,
// potentially conflict and are not both functions
namespace A { int x; }
namespace B { int x; }
void f() {
  using A::x;
  using B::x;
}
int main() { f(); return 0; }
