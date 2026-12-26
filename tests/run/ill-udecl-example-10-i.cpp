// expect: ill-formed
// [namespace.udecl]/10, example: B::i, named by a using-declaration that inhabits the block scope,
// potentially conflicts with the variable i declared there ([basic.scope.scope]/6)
namespace B { int i; }
void func() {
  int i;
  using B::i;                           // error: conflicts
}
int main() { func(); return 0; }
