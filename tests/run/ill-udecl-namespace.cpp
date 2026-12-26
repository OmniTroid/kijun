// expect: ill-formed
// [namespace.udecl]/6: a using-declaration shall not name a namespace
namespace N { namespace P { int x; } }
using N::P;
int main() { return 0; }
