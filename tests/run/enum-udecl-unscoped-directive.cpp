// expect: exit 0
// [basic.lookup.general]/1: an unscoped enumerator found through a using-directive and through the
// using-enum-declaration is one entity
namespace N { enum E { x = 3 }; }
using namespace N;
using enum N::E;
int main() { return x == 3 ? 0 : 1; }
