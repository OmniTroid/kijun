// expect: ill-formed
// [namespace.udecl]/8: using D2::i also names C::i, which using D1::i names in the same class scope (the
// example's second error)
struct C {
  int i;
};
struct D1 : C { };
struct D2 : C { };
struct D3 : D1, D2 {
  using D1::i;
  using D2::i;
};
int main() { return 0; }
