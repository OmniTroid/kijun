// expect: exit 5
// [expr.ref]/2: in `t.k` naming a static member, the object expression is a discarded-value
// expression, evaluated as the left operand of a comma ([expr.comma]/1); naming the variable `t` is
// nothing [expr.const.core]/2 excludes, so `t.k` and `(1, 2)` are constant expressions
// ([class.static.data]/4, [stmt.switch]/2). Both implementations rejected them before S12.
struct T { static const int k = 3; };
T t;
struct U { static const int n = t.k; static const int m = (1, 2); };
int main() { switch (3) { case t.k: return U::n + U::m; default: return 0; } }
