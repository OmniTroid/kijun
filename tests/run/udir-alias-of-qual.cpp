// expect: exit 0
// [namespace.udir]/1: a using-directive with a nested-name-specifier, and one naming a namespace alias
// ([namespace.alias]/4: it denotes the alias's namespace)
namespace A { namespace B { int b = 5; } namespace C { int c = 6; } }
using namespace A::B;
namespace K = A::C;
using namespace K;
int main() { return b + c == 11 ? 0 : 1; }
