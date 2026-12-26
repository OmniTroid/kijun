// expect: exit 3
// [namespace.def.general]/2, [namespace.qual]/1: a namespace definition introduces N; N::f is found by
// qualified lookup in it
namespace N { int f() { return 3; } }
int main() { return N::f(); }
