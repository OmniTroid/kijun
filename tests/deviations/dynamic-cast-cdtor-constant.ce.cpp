// [class.cdtor]/6, [expr.const.core]/2: in B's constructor, run for D's base class subobject, a dynamic_cast
// of a pointer to its sibling A, neither B nor a base of B: undefined, so not a constant expression
struct A { virtual ~A() = default; constexpr A() {} };
struct D;
struct B { const void* r; constexpr B(A* a); virtual ~B() = default; };
struct D : A, B { constexpr D() : B((A*)this) {} };
constexpr B::B(A* a) : r(dynamic_cast<D*>(a)) {}
constexpr D d;
int main() { return d.r != nullptr; }
