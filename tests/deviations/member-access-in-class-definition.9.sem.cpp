// expect: exit 108
// [expr.ref]/5: the definition of O includes that of the nested class N, declared within it
// ([class.nest]/1), so `o.a` in the member-specification of N appears in the definition of O
struct O { long a; static O o; struct N { static const int k = sizeof(o.a); int c : sizeof(o.a); }; };
int main() { O::N n{}; n.c = 100; return O::N::k + n.c; }
