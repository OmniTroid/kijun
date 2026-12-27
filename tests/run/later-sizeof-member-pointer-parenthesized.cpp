// expect: not in the reference yet
// [dcl.name]/1: `int(C::*)` is a nofun-type-id, a parenthesized ptr-nofun-declarator with a ptr-operator of a
// nested-name-specifier ([dcl.decl.general]/5); before S47 called ill-formed ("expected a member name after '::'"), a bug
struct C { int m; };
int main() { return sizeof(int(C::*)) == sizeof(int C::*) ? 0 : 1; }
