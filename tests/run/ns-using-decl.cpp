// expect: exit 2
// [namespace.udecl]/1: a using-declaration at block scope names the variable N::x (before S26 not in the
// reference yet)
namespace N { int x = 2; }
int main() { using N::x; return x; }
