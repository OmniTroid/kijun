// expect: ill-formed
// [namespace.udecl]/10: the variable N::x, named by the using-declaration, and the namespace x defined
// after it in the same scope correspond and are different entities
namespace N { int x; }
using N::x;
namespace x { }
int main() { return 0; }
