// expect: exit 1
// [conv.ptr]/3, [expr.const.core]/2: a constexpr pointer to the virtual base class subobject of a static object
// (S46, MODEL.md 14 [I]).
struct A { int a; };
struct D : virtual A { int d; };
D d;
constexpr A* p = &d;
int main() { return p == &d; }
