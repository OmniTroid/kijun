// expect: ill-formed
// [expr.sizeof]/1 with [dcl.array]: the bound is not known in the initializer
int main() { int a[] = {sizeof a}; return 0; }
