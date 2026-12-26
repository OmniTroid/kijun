// expect: exit 0
// [namespace.alias]/1: an alias declared in a namespace is its member, found by qualified lookup
namespace A { namespace Deep { int v = 9; } }
namespace N { namespace D = A::Deep; }
int main() { return N::D::v == 9 ? 0 : 1; }
