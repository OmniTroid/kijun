// expect: exit 0
// [basic.scope.pdecl]/4: the locus of a using-declarator is immediately after it, so a use before it
// finds the outer declaration
int x = 1;
namespace N { int x = 2; }
int f() {
  int r = x;
  using N::x;
  return r * 10 + x;
}
int main() { return f() == 12 ? 0 : 1; }
