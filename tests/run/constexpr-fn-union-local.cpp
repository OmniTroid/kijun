// expect: exit 12
// [expr.const.core]/2, [class.union.general]/5: a local union whose active member an assignment changes, read through
// the active member (S53)
union U { int i; long l; };
constexpr long f() { U u = {1}; u.l = 5; long a = u.l; u.i = 7; return a + u.i; }
static_assert(f() == 12);
int main() { return f(); }
