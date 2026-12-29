// expect: ill-formed
// [class.base.init]/18, [expr.const.core]/2: a dynamic_cast whose operand is `this` in the mem-initializer for the base
// class A, before it has completed: undefined, so not a core constant expression
struct A { const void* r; constexpr A(const void* p) : r(p) {} constexpr virtual ~A() {} };
struct D : A { constexpr D() : A(dynamic_cast<const void*>(this)) {} };
constexpr bool g() { D d; return d.r != nullptr; }
static_assert(g());
int main() { return 0; }
