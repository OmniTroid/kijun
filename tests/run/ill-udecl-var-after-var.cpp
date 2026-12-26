// expect: ill-formed
// [namespace.udecl]/10: N::x, named by a using-declaration that inhabits the global scope, potentially
// conflicts with the variable x declared there before it
namespace N { int x; }
int x;
using N::x;
int main() { return 0; }
