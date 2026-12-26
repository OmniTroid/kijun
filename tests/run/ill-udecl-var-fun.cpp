// expect: ill-formed
// [namespace.udecl]/10: the variable A::f and the function B::f, named by two using-declarations of one
// scope, correspond ([basic.scope.scope]/4) and are not both functions
namespace A { int f; }
namespace B { int f(int) { return 1; } }
using B::f;
using A::f;
int main() { return 0; }
