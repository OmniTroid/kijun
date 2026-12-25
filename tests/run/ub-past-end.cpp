// expect: undefined: indirection through a past-the-end pointer [expr.unary.op]/1
int main() { int a[3]; a[0] = 0; return a[3]; }
