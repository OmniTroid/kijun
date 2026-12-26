// expect: ill-formed
// [basic.lookup.argdep]/1: a function declaration that inhabits the block scope suppresses
// argument-dependent lookup, whatever the using-declarator beside it names; M::f is not found
namespace M { struct S { }; int f(S) { return 1; } }
namespace N { int f(int) { return 2; } }
int main() {
  int f(char);
  using N::f;
  M::S s;
  return f(s);
}
