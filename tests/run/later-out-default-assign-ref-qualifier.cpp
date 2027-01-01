// expect: not in the reference yet: line 5: a defaulted assignment operator with a ref-qualifier is not in the reference yet
// [dcl.fct.def.default]/2: an explicitly-defaulted copy assignment operator may have the `&` ref-qualifier; one defaulted after its
// first declaration with it stops, as one defaulted in its class does (S86)
struct S { int x; S& operator=(const S&) &; };
S& S::operator=(const S&) & = default;
int main() { S a, b; a.x = 1; b.x = 2; a = b; return a.x - 2; }
