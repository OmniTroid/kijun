// expect: not in the reference yet
// [basic.types.general]/9, [namespace.udecl]/13: a class literal by an inherited constexpr constructor, in a constexpr variable
struct B { int v; constexpr B(int x) : v(x) {} };
struct D : B { using B::B; };
constexpr D d(4);
int main() { return d.v - 4; }
