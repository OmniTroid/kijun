// expect: exit 1
// [conv.ptr]/3, [expr.eq]/4: the virtual base class subobject reached from either base class subobject is the most
// derived object's one, in constant expressions (S46)
struct A { int a; };
struct B : virtual A { int b; };
struct C : virtual A { int c; };
struct D : B, C { int d; };
D d;
constexpr A* p = &d;
constexpr B* pb = &d;
constexpr C* pc = &d;
static_assert(p == static_cast<A*>(pb));
int main() { return static_cast<A*>(pc) == p; }
