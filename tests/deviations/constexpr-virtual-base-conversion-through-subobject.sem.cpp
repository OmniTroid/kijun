// expect: exit 1
// [conv.ptr]/3, [expr.const.core]/2, /9: a constexpr pointer to the B subobject of a static object converted to B's
// virtual base class A: no bullet of /2 names the conversion, and the object is within its lifetime throughout the
// evaluation, so it is a core constant expression, the A subobject of the most derived object d (S46). GCC rejects it
// (catalogue entry constexpr-virtual-base-conversion-through-subobject).
struct A { int a; };
struct B : virtual A { int b; };
struct D : B { int d; };
D d;
constexpr B* pb = &d;
constexpr A* p = pb;
int main() { return p == &d; }
