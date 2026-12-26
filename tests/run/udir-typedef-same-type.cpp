// expect: exit 3
// [basic.lookup.general]/1: two typedef-names of one type found through two using-directives denote one
// entity, the type: not ambiguous
namespace A { typedef int T; }
namespace B { typedef int T; }
using namespace A;
using namespace B;
int main() { T x = 3; return x; }
