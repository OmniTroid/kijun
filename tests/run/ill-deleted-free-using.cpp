// expect: ill-formed: line 5: the function 'g' is deleted
// [dcl.fct.def.delete]/2, [namespace.udecl]/1: a using-declaration names a deleted function that a call selects (S86)
namespace N { void g(int) = delete; int g(long) { return 3; } }
using N::g;
int main() { g(1); }
