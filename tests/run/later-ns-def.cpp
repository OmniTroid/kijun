// expect: not in the reference yet
// [namespace.def]: a namespace definition, which the subset does not model yet, not an ill-formed
// program
namespace N { int f() { return 3; } }
int main() { return N::f(); }
