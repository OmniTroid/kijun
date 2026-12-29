// expect: exit 4
// [basic.types.general]/9, [namespace.udecl]/13: a class literal by an inherited constexpr constructor, in a constexpr
// variable, constant-initialized by the inherited constructor's invocation (S55; S52 stopped at the class result)
struct B { int v; constexpr B(int x) : v(x) {} };
struct D : B { using B::B; };
constexpr D d(4);
static_assert(d.v == 4);
int main() { return d.v; }
