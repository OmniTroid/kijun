// expect: ill-formed
// [namespace.def.general]/6, [namespace.qual]/1: qualified lookup in N includes the members of its
// inline namespace I even though N declares x: N::x finds N::x and N::I::x, not one entity
// ([basic.lookup.general]/1)
namespace N {
  int x = 1;
  inline namespace I { int x = 2; }
}
int main() { return N::x; }
