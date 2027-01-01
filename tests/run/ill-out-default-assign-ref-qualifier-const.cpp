// expect: ill-formed
// [dcl.fct.def.default]/2's last bullet: `const S&` where the implicitly declared one takes `S&`, defaulted after its first
// declaration, with the `&` ref-qualifier: ill-formed (S89)
struct M { M& operator=(M&); };
struct S { M m; S& operator=(const S&) &; };
S& S::operator=(const S&) & = default;
int main() { return 0; }
