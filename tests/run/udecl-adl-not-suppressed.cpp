// expect: exit 0
// [basic.lookup.argdep]/1: a block-scope using-declarator names namespace-scope function declarations,
// none inhabiting a block scope, so argument-dependent lookup is not suppressed and finds M::f
namespace M { struct S { }; int f(S) { return 1; } }
namespace N { int f(int) { return 2; } }
int main() {
  using N::f;
  M::S s;
  return f(s) * 10 + f(0) == 12 ? 0 : 1;
}
