// expect: exit 0
// [namespace.udecl]/10: two using-declarators of D naming functions with the same parameter-type-list
// through two different bases do not make the program ill-formed, they being functions; a call choosing
// between them by another argument is not ambiguous
struct B1 { int f(int) { return 1; } };
struct B2 { int f(int) { return 2; } int f(double) { return 3; } };
struct D : B1, B2 {
  using B1::f;
  using B2::f;
};
int main() { D d; return d.f(0.5) == 3 ? 0 : 1; }
