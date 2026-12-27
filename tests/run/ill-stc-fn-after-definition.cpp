// expect: ill-formed
// [dcl.stc]/6: inconsistent linkage, static after a definition with external linkage
int g() { return 0; }
static int g();
int main() { return g(); }
