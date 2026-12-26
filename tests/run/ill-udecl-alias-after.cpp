// expect: ill-formed
// [namespace.udecl]/10: the function N::f, named by the using-declaration, and the namespace alias f
// declared after it in the same scope correspond and are different entities
namespace N { int f() { return 0; } }
namespace M { }
using N::f;
namespace f = M;
int main() { return 0; }
