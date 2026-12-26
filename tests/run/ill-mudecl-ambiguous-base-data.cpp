// expect: ill-formed
// [namespace.udecl]/15, [expr.ref]/9: using D1::i designates the member C::i, not a subobject, so d.i
// designates a member of C, an ambiguous base of D3
struct C { int i; };
struct D1 : C { };
struct D2 : C { };
struct D3 : D1, D2 {
  using D1::i;
};
int main() {
  D3 d;
  d.i = 1;
  return 0;
}
