// expect: exit 0
// [namespace.unnamed]/1, [namespace.def.general]/6: an inline unnamed namespace: its members are used
// as members of N by N::x
namespace N { inline namespace { int x = 3; } }
int main() { return N::x == 3 ? 0 : 1; }
