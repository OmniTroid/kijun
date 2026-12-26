// expect: ill-formed
// [namespace.udecl]/10: two data members named by using-declarators of the same class scope potentially
// conflict and are not functions
struct B1 { int x; };
struct B2 { int x; };
struct D : B1, B2 {
  using B1::x;
  using B2::x;
};
int main() { return 0; }
