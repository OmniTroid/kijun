// expect: ill-formed
// [namespace.udecl]/10, example: the variable A::g potentially conflicts with the function B::g(char),
// both named by using-declarations that inhabit one scope, and they are not both functions
namespace A { int g; }
namespace B { struct g { }; void g(char) { } }
void func() {
  using B::g;
  using A::g;                           // error: conflicts with B::g
}
int main() { func(); return 0; }
