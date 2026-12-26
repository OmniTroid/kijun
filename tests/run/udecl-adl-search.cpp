// expect: exit 0
// [basic.lookup.argdep]/4: the lookup in an associated namespace is a search, which replaces a
// using-declarator by the declarations it names ([basic.lookup.general]/3): M's using-declarator names N::f
namespace M { struct S { }; }
namespace N { int f(M::S) { return 3; } }
namespace M { using N::f; }
int main() {
  M::S s;
  return f(s) == 3 ? 0 : 1;
}
