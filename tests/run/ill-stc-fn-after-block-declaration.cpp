// expect: ill-formed
// [dcl.stc]/6: the block-scope declaration gave g external linkage
int f() { int g(); return g(); }
static int g() { return 2; }
int main() { return f(); }
