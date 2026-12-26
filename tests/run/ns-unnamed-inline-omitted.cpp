// expect: exit 0
// [namespace.unnamed]/1, [namespace.def.general]/4: the unnamed namespace declared inline by its first
// definition, extended by one without inline; N::b is found through N's inline namespace set
namespace N {
  inline namespace { int a = 1; }
  namespace { int b = 2; }
}
int main() { return N::a + N::b == 3 ? 0 : 1; }
