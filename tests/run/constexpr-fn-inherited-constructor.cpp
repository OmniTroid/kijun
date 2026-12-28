// expect: exit 0
// [namespace.udecl]/13: a constexpr constructor inherited, invoked at run time
struct B { int v; constexpr B(int x) : v(x) {} };
struct D : B { using B::B; };
int main() { D d(4); return d.v - 4; }
