// expect: exit 0
// [namespace.def.general]/6: a member of an inline namespace is used as a member of the enclosing
// namespace: unqualified through the implicit using-directive, qualified by N:: (N's inline namespace
// set is searched, [namespace.qual]/1) and by its own name
namespace N {
  inline namespace I { int x = 6; }
  int f() { return x; }
}
int main() { return N::x + N::I::x + N::f() == 18 ? 0 : 1; }
