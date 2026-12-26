// expect: ill-formed
// [namespace.udecl]/1, [basic.lookup.general]/1: qualified lookup for the using-declarator finds no
// declaration
namespace N { int x; }
using N::y;
int main() { return 0; }
