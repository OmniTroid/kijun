// [class.cdtor]/4, [expr.const.core]/2: B's destructor, run before A's in D's destruction, calls a virtual
// function through a pointer to its sibling A, neither B nor a base of B: not a constant expression
struct A { constexpr virtual int f() const { return 1; } constexpr virtual ~A() {} };
struct B { const A* sib = nullptr; int* out = nullptr; constexpr virtual ~B() { if (sib) *out = sib->f(); } };
struct D : A, B { constexpr int f() const override { return 2; } constexpr D(int* o) { sib = this; out = o; } };
constexpr int run() { int r = 0; { D d(&r); } return r; }
static_assert(run() > 0);
int main() { return 0; }
