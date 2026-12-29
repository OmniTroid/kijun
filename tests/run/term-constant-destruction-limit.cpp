// expect: exit 0
// expect constexpr-steps 40: undefined: a non-static member of an object referred to after its destructor finished [class.cdtor]/1
// expect constexpr-depth 8: undefined: a non-static member of an object referred to after its destructor finished [class.cdtor]/1
// [basic.start.term]/3, [expr.const.defns]/3, [expr.const.core]/2, [implimits]: d's and e's destructors modify only their
// objects, so they have constant destruction and are destroyed after r, whose destructor reads them; under a policy limit
// that d's hypothetical destruction (100 full-expressions) or e's (9 nested constexpr invocations) exceeds, they have none,
// and are destroyed in /4's order, before r: its reads are then undefined.
extern "C" int putchar(int);
constexpr int depth(int n) { return n == 0 ? 0 : depth(n - 1); }
struct D { int v; constexpr ~D() { for (int i = 0; i < 100; i++) v = v + 0; } };
struct E { int v; constexpr ~E() { v = v + depth(8); } };
struct R { ~R(); };
R r;
D d{5};
E e{6};
R::~R() { putchar('0' + d.v); putchar('0' + e.v); }
int main() { return 0; }
