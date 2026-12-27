// expect: ill-formed
// [expr.const.core]/2, [expr.static.cast]/8: converting 5 to an enumeration whose values are 0 and 1 has undefined
// behavior, so the initialization of the constexpr variable is not a constant expression ([dcl.constexpr]/6)
enum E { a, b };
constexpr E e = static_cast<E>(5);
int main() { return e; }
