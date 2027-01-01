// expect: exit 3
// [namespace.udecl]/1, [dcl.fct.def.delete]/2: a using-declaration names a deleted function and another; the call selects the
// one that is not deleted (S86)
namespace N { void g(int) = delete; int g(long) { return 3; } }
using N::g;
int main() { return g(1L); }
