// expect: ill-formed
// [class.mem.general]/8, [expr.sizeof]/1: the initializer of a static data member is not a
// complete-class context; the nested class defined after it is incomplete there.
struct O { struct I; static const int n = sizeof(I); struct I { int a; }; };
int main() { return O::n; }
