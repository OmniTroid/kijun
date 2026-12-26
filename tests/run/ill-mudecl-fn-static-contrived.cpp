// expect: ill-formed
// [over.call.func]/3: in a static member function of D there is no this, so the implied object argument is
// a contrived object, and overload resolution selecting the non-static B::f, named by the
// using-declarator, makes the call ill-formed
struct B { int f(int) { return 1; } };
struct D : B {
  using B::f;
  static int st() { return f(0); }
};
int main() { return D::st(); }
