// expect: ill-formed
// [expr.static.cast]/10, [expr.const.core]/2: a static_cast of a pointer to a B that is not a base class subobject of
// a D to D* has undefined behavior, so the initializer of the constexpr variable is not a constant expression (S46).
// GCC accepts it (catalogue entry constexpr-downcast-wrong-object).
struct B { int b; };
struct D : B { int d; };
B b;
constexpr D* q = static_cast<D*>(&b);
int main() { return 0; }
