// expect: exit 0
// [enum.udecl]/2, [basic.lookup.general]/1: two namespaces whose using-enum-declarations name one enumerator,
// both nominated: the declarations found denote one entity, not ambiguous
enum class E { x = 3 };
namespace A { using enum E; }
namespace B { using enum E; }
using namespace A;
using namespace B;
int main() { return (int)x == 3 ? 0 : 1; }
