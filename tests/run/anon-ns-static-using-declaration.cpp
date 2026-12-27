// expect: exit 5
// [namespace.udecl]/1, [basic.lookup.general]/3: a using-declarator names the member of an anonymous union
// of a namespace
namespace N { static union { int a; long b; }; }
using N::a;
int main() { a = 5; return N::a; }
