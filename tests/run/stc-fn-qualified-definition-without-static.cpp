// expect: exit 1
// [dcl.meaning.general]/3, [dcl.stc]/6: ... and without static, which keeps its internal linkage
namespace N { static int f(); }
int N::f() { return 1; }
int main() { return N::f(); }
