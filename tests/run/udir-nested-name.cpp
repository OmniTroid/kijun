// expect: exit 0
// [basic.lookup.qual.general]/1, [basic.lookup.unqual]/2: the name before :: is found through a
// using-directive
namespace O { namespace A { int v = 3; } }
using namespace O;
int main() { return A::v == 3 ? 0 : 1; }
