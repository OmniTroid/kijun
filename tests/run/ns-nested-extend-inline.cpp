// expect: exit 0
// [namespace.def.general]/4, /8: namespace A::B extends the inline namespace A::B without repeating
// inline, and its members stay members of A's inline namespace set
namespace A { inline namespace B { int x = 1; } }
namespace A::B { int y = 2; }
int main() { return A::x + A::y == 3 ? 0 : 1; }
