// expect: exit 0
// [enum.udecl]/1, [basic.lookup.general]/4: the variable N::E does not hide the enumeration N::E from the
// type-only qualified lookup ([namespace.qual]/1)
namespace N { enum class E { x = 3 }; int E; }
using enum N::E;
int main() { return (int)x == 3 ? 0 : 1; }
