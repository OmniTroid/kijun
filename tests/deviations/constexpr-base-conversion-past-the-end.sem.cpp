// expect: ill-formed
// [conv.ptr]/3, [defns.undefined], [expr.const.core]/2: [conv.ptr]/3 gives a result only for a pointer to an object of
// the derived class, so converting a pointer past the end of a D to B* has undefined behavior, and the initializer of
// the constexpr variable is not a constant expression (S46). GCC accepts it (catalogue entry
// constexpr-base-conversion-past-the-end).
struct B { int b; };
struct D : B { int d; };
D d;
constexpr B* p = &d + 1;
int main() { return 0; }
