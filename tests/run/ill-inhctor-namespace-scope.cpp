// expect: ill-formed
// [namespace.udecl]/7, [class.qual]/1: B::B names B's constructors, class members, outside a member-declaration
struct B { B(int) { } };
using B::B;
int main() { return 0; }
