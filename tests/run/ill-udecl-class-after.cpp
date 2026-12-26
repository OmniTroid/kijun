// expect: ill-formed
// [namespace.udecl]/10: the class N::S, named by the using-declaration, and the class ::S defined after
// it in the same scope correspond and are different entities
namespace N { struct S { }; }
using N::S;
struct S { int v; };
int main() { return 0; }
