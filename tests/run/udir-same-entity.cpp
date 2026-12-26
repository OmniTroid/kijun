// expect: exit 0
// [basic.lookup.general]/1, [namespace.qual]/2 (note): one declaration found through two
// using-directives is not ambiguous
namespace A { int a = 4; }
namespace B { using namespace A; }
namespace C { using namespace A; }
using namespace B;
using namespace C;
int main() { return a == 4 ? 0 : 1; }
