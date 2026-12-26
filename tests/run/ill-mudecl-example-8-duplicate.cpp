// expect: ill-formed
// [namespace.udecl]/8: a declaration named by two using-declarators that inhabit the same class scope
struct C {
  int i;
};
struct D1 : C { };
struct D2 : C { };
struct D3 : D1, D2 {
  using D1::i;                  // OK, equivalent to using C::i
  using D1::i;                  // error: duplicate
};
int main() { return 0; }
