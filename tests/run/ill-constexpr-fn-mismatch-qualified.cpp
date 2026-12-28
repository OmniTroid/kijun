// expect: ill-formed
// [dcl.constexpr]/1: a constexpr function of a namespace defined by a qualified name without the specifier
namespace N { constexpr int f(); }
int N::f() { return 2; }
int main() { return 0; }
