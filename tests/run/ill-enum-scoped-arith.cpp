// expect: ill-formed
// [expr.arith.conv]/1: a scoped enumeration is not converted
enum class E { a }; int main() { return static_cast<int>(E::a + E::a); }
