// expect: ill-formed
// [dcl.stc]/6: inconsistent linkage
int g();
static int g() { return 0; }
int main() { return g(); }
