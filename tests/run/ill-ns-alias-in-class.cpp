// expect: ill-formed
// [class.mem.general]/1: a namespace-alias-definition is not a member-declaration
namespace A { }
struct S { namespace B = A; };
int main() { return 0; }
