// expect: ill-formed
// [namespace.udecl]/10: at block scope, N::x named by a using-declaration and the block variable x
// declared after it potentially conflict
namespace N { int x; }
int main() {
  using N::x;
  int x = 1;
  return x;
}
