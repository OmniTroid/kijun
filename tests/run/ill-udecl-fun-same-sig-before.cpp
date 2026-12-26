// expect: ill-formed
// [namespace.udecl]/10: ::f(int), declared before the using-declaration, potentially conflicts with
// N::f(int), which it names
namespace N { int f(int) { return 1; } }
int f(int) { return 2; }
using N::f;
int main() { return 0; }
