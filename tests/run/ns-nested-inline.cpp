// expect: exit 6
// [namespace.def.general]/8: namespace A::inline B is namespace A { inline namespace B { } }, so B's x
// is A::x (/6)
namespace A::inline B { int x = 6; }
int main() { return A::x; }
