// expect: exit 0
// [namespace.udecl]/8: using D1::i names C::i; the example without its two duplicates. C is an
// ambiguous base of D3, so i is named through D1 ([expr.ref]/9)
struct C {
  int i;
};
struct D1 : C { };
struct D2 : C { };
struct D3 : D1, D2 {
  using D1::i;                  // OK, equivalent to using C::i
};
int main() {
  D3 d;
  d.D1::i = 1;
  d.D2::i = 2;
  return d.D1::i == 1 && d.D2::i == 2 ? 0 : 1;
}
