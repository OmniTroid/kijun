// expect: ill-formed
// [expr.const.core]/2: "an invocation of a non-constexpr function": the final overrider a virtual call reaches in the
// dynamic type ([class.virtual]/2, [expr.call]/2) is not constexpr, though the function named is
struct A { constexpr virtual int f() const { return 1; } };
struct B : A { int f() const override { return 2; } };
constexpr int g() { B b; const A& r = b; return r.f(); }
static_assert(g() == 2);
int main() { return 0; }
