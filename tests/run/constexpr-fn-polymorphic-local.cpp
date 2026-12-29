// expect: exit 2
// [expr.const.core]/2, [class.default.ctor]/4: a local of a polymorphic class created within the evaluation, whose
// implicitly defined default constructor records its dynamic type (S56; before, S53 to S55 stopped), and a virtual call on
// it ([class.virtual]/2)
struct A { virtual constexpr int v() const { return 1; } int k = 2; };
constexpr int f() { A a; return a.k * 10 + a.v(); }
static_assert(f() == 21);
int main() { return f() / 10; }
