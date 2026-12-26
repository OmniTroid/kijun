// expect: exit 15
// [namespace.def.general]/9: namespace A::B { ... } is namespace A { namespace B { ... } }; A is
// extended afterwards and B with it
namespace A::B { int x = 7; }
namespace A { namespace B { int y = x + 1; } int z = B::y; }
namespace A { int w = B::x + z; }
int main() { return A::w; }
