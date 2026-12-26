// expect: ill-formed
// [class.member.lookup]/11: f() selects B1::f(), whose implied object argument converts to B1, an
// ambiguous base of D
struct B1 {
  void f();
  static void f(int);
  int i;
};
struct B2 {
  void f(double);
};
struct I1: B1 { };
struct I2: B1 { };
struct D: I1, I2, B2 {
  using B1::f;
  using B2::f;
  void g() {
    f();                        // Ambiguous conversion of this
  }
};
int main() { return 0; }
