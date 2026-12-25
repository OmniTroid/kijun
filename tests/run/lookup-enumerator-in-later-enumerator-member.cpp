// expect: exit 2
// [basic.scope.pdecl]/12: an enumerator is declared after its enumerator-definition, so a later
// enumerator of a member enumeration names it; the enumerators are members afterwards
// ([class.mem.general]/5).
struct S { enum { a = 1, b = a + 1 }; };
int main() { return S::b; }
