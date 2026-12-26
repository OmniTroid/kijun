// expect: exit 0
// [basic.scope.block]/2, [basic.scope.scope]/4: a using-declarator in the outermost block of a function
// body naming N::x does not correspond to the parameter x, so it does not conflict with it; it hides it
namespace N { int x = 5; }
int f(int x) {
  using N::x;
  return x;
}
int main() { return f(1) == 5 ? 0 : 1; }
