// expect: ill-formed
// [expr.const.core]/2: the class temporary's initialization reads a variable not usable in constant expressions
struct S { int v; };
int i = 3;
static_assert(S{i}.v == 3);
int main() { return 0; }
