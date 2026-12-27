// expect: ill-formed
// [dcl.stc]/6: static on a definition by a qualified name of a function with external linkage
namespace N { int f(); }
static int N::f() { return 1; }
int main() { return N::f(); }
