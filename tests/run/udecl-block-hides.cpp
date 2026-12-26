// expect: exit 0
// [namespace.udecl]/2 (note), [basic.lookup.unqual]/1: a using-declarator at block scope binds the
// name in the block scope, so it hides the outer declaration there, and its effect ends with the block
int x = 1;
namespace N { int x = 2; }
int main() {
  int r = 0;
  {
    using N::x;
    r = x;
  }
  return r * 10 + x == 21 ? 0 : 1;
}
