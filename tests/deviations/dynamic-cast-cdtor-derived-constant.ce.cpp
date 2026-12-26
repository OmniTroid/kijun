// [class.cdtor]/6, [expr.const.core]/2: in B's constructor, a dynamic_cast of a pointer of static type D*
// to the D under construction, D being neither B nor a base of B: undefined, so not a constant expression
struct D;
struct B { const void* r; constexpr B(D* d); virtual ~B() = default; };
struct D : B { constexpr D() : B(this) {} };
constexpr B::B(D* d) : r(dynamic_cast<void*>(d)) {}
constexpr D d;
int main() { return d.r != nullptr; }
