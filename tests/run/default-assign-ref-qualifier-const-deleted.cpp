// expect: exit 0
// [dcl.fct.def.default]/2's last bullet: `const S&` where the implicitly declared one takes `S&` (M's operator= takes `M&`)
// defines the operator defaulted on its first declaration as deleted, with the `&` ref-qualifier too; unused, the program is
// well-formed (S89)
struct M { M& operator=(M&); };
struct S { M m; S& operator=(const S&) & = default; };
int main() { return 0; }
