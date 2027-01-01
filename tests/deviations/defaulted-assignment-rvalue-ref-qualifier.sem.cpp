// expect: ill-formed
// [dcl.fct.def.default]/2: an explicitly defaulted assignment operator may have the `&` ref-qualifier, not `&&`: the
// implicitly declared one has none, and `&&` is not among the allowed differences (S89)
struct S { int v; S& operator=(const S&) && = default; };
int main() { return 0; }
