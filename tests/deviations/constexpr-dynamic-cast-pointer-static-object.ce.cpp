// [expr.dynamic.cast]/8, [expr.const.core]/2, /9: `dynamic_cast<void*>(&d)` for a static object d not usable in constant
// expressions: /9 makes d's dynamic type constexpr-unknown, and the subset reads /2's bullet "a dynamic_cast ... on a
// glvalue that refers to an object whose dynamic type is constexpr-unknown" as covering a pointer operand too, so the
// initializer is not a constant expression (MODEL.md 9.2 [I], S50; candidate Core issue: the bullet says "on a
// glvalue"). The reference stops on it. GCC accepts it; Clang rejects it.
struct B { virtual ~B() {} };
struct D : B { };
D d;
constexpr void* v = dynamic_cast<void*>(&d);
int main() { return v == &d ? 0 : 1; }
