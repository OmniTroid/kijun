// expect: ill-formed
// [namespace.udecl]/10, example: A::h, named by the using-declaration, potentially conflicts with the
// block-scope declaration of ::h() ([basic.scope.scope]/6: they correspond and denote different entities)
namespace A { void h() { } }
void func() {
  void h();
  using A::h;                           // error: conflicts
}
int main() { func(); return 0; }
