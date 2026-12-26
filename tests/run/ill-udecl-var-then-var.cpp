// expect: ill-formed
// [namespace.udecl]/10: N::x, named by a using-declaration that inhabits the global scope, potentially
// conflicts with the variable x declared there after it ([basic.scope.scope]/6)
namespace N { int x; }
using N::x;
int x;
int main() { return 0; }
