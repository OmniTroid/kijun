// expect: ill-formed
// [namespace.udecl]/10, [over.match.best.general]/3: B1::f(int) and B2::f(int), named by two
// using-declarators of D, are both functions, so they do not conflict; as members of D their implicit
// object parameters are both D&, and the call is ambiguous
struct B1 { int f(int) { return 1; } };
struct B2 { int f(int) { return 2; } };
struct D : B1, B2 {
  using B1::f;
  using B2::f;
};
int main() { D d; return d.f(0); }
