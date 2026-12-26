// [class.base.init]/18, [expr.const.core]/2: a dynamic_cast whose operand refers to D during its
// ctor-initializer, before the mem-initializer for its base class A has completed: undefined, so not a
// constant expression
struct A { const void* r; virtual ~A() = default; constexpr A(const void* p) : r(p) {} };
struct X { virtual ~X() = default; constexpr X() {} };
struct D : X, A { constexpr D() : A(dynamic_cast<void*>(static_cast<X*>(this))) {} };
constexpr D d;
int main() { return d.r != nullptr; }
