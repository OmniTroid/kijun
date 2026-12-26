// expect: exit 0
// [enum.udecl]/2, [namespace.qual]/1: in the namespace of an unscoped enumeration, `N::x` finds the enumerator
// and the using-declarator naming it, one declaration
namespace N { enum E { x = 3 }; using enum E; }
int main() { return N::x == 3 ? 0 : 1; }
