// expect: exit 0
// [dcl.link]/7, [namespace.udecl]/10: N::f and ::f, both with C language linkage, are one function, so the
// declaration the using-declarator names and the global one do not potentially conflict
namespace N { extern "C" int f(); }
extern "C" int f() { return 4; }
using N::f;
int main() { return f() == 4 ? 0 : 1; }
