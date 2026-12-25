// expect: not in the reference yet
// [namespace.udecl]: a using-declaration of a namespace member
namespace N { int x = 2; }
int main() { using N::x; return x; }
