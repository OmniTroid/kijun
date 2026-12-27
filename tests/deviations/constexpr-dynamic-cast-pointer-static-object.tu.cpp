// [expr.dynamic.cast]/8, [expr.const.core]/2, /9: `dynamic_cast<void*>(&d)` for a static object d: its operand is a
// prvalue, not "a glvalue that refers to an object whose dynamic type is constexpr-unknown", and no other bullet of
// /2 applies, so the initializer is a constant expression by the letter of the draft (candidate Core issue: /9 makes
// d's dynamic type constexpr-unknown, and the bullet may be meant for pointer operands too; the subset does not
// evaluate dynamic_cast in constant expressions). Clang rejects it; GCC accepts it.
struct B { virtual ~B() {} };
struct D : B { };
D d;
constexpr void* v = dynamic_cast<void*>(&d);
int main() { return v == &d ? 0 : 1; }
