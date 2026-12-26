// expect: not in the reference yet
// [namespace.udecl]: a using-declaration at block scope
namespace N { int x = 2; }
int main() {
  using N::x;
  return x - 2;
}
