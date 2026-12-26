// expect: exit 3
// [expr.ref]/5, [class.nest]/1: `o.f()` in the member-specification of O::I appears in the definition
// of O, the definition of I being part of it
struct O { int f() { return 3; } static O o; struct I { static inline int x = o.f(); }; };
O O::o;
int main() { return O::I::x; }
