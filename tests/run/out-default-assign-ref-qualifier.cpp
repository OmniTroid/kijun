// expect: exit 0
// [dcl.fct.def.default]/2: an explicitly-defaulted copy assignment operator may have the `&` ref-qualifier; defaulted after its
// first declaration it is user-provided and defined there (/5), and assigns member by member ([class.copy.assign]/12; S89)
struct S { int x; S& operator=(const S&) &; };
S& S::operator=(const S&) & = default;
int main() { S a, b; a.x = 1; b.x = 2; a = b; return a.x - 2; }
