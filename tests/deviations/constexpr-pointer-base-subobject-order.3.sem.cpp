// expect: ill-formed
// [expr.rel]/4, /5, [conv.ptr]/3: members of two base class subobjects reached through constexpr pointers converted to
// the base classes (S46): neither is required to compare greater, so the result is unspecified, not constant
struct A { int x; };
struct B { int y; };
struct D : A, B { int z; };
D d;
constexpr A* pa = &d;
constexpr B* pb = &d;
static_assert(&pa->x < &pb->y);
int main() { return 0; }
