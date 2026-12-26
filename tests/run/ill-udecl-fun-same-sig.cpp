// expect: ill-formed
// [namespace.udecl]/10: N::f(int), named by the using-declaration, and ::f(int) declared after it in the
// same scope correspond ([basic.scope.scope]/4: the same parameter-type-list) and declare different
// entities, so they potentially conflict
namespace N { int f(int) { return 1; } }
using N::f;
int f(int) { return 2; }
int main() { return 0; }
