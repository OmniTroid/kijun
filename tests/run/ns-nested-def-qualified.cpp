// expect: exit 7
// [namespace.def.general]/9: a nested-namespace-definition, namespace A { namespace B { ... } }
namespace A::B { int x = 7; }
int main() { return A::B::x; }
