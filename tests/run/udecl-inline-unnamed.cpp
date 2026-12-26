// expect: exit 0
// [namespace.udecl]/1: qualified lookup for the using-declarator finds members of an inline namespace
// of the namespace ([namespace.qual]/1, [namespace.def.general]/7) and of an unnamed namespace
// ([namespace.unnamed]/1), named by ::
namespace N {
  inline namespace I { int x = 3; }
}
namespace { int y = 4; }
using N::x;
int main() {
  using ::y;
  using N::I::x;
  return x + y == 7 ? 0 : 1;
}
