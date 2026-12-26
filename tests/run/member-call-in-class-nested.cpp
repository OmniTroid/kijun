// expect: exit 8
// [class.nest]/1, [basic.lookup.qual.general]/3: in the member-specification of O::I, defined in that
// of O, `O::f()` and the unqualified `f()` call the static member function of O declared before I
struct O { static int f() { return 4; } struct I { static inline int x = O::f(); static inline int y = f(); }; };
int main() { return O::I::x + O::I::y; }
