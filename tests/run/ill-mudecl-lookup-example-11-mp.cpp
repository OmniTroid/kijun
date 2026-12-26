// expect: ill-formed
// [class.member.lookup]/11, [conv.mem]/2: &D::i has type int B1::*, which does not convert to int D::*
// since B1 is an ambiguous base of D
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
    int D::* mpD = &D::i;       // Ambiguous conversion
  }
};
int main() { return 0; }
