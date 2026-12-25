// expect: exit 12
// [basic.lookup.qual.general]/3, [class.member.lookup]/3: `S::a` in a bit-field width
// ([class.bit]/1) and in a member enumerator's value ([dcl.enum]/5), both constant expressions of the
// member-specification, finds the data member `a` declared before it: its point of declaration
// ([basic.scope.pdecl]/1) precedes them. Both implementations called these ill-formed ("no member
// named 'a' is declared before this point") before S12.
struct S { int a; int b : sizeof(S::a); enum { N = sizeof(S::a) }; };
int main() { return sizeof(S) + S::N; }
