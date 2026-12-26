// expect: exit 0
// [namespace.def.general]/2: the identifier of a namespace-definition is looked up in the namespace
// where it appears and in its inline namespace set, so namespace X in N extends N::I::X, whose
// target scope is I's
namespace N {
  inline namespace I { namespace X { int a = 1; } }
  namespace X { int b = 2; }
}
int main() { return N::X::a + N::I::X::b == 3 ? 0 : 1; }
