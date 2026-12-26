// expect: exit 0
// [class.member.lookup]/11: the example without its two errors: f(0) selects the static B1::f(int) and
// f(0.0) B2::f(double); its &D::i, unambiguous, which Clang and GCC reject, is the probe of the catalogue
// entry address-of-member-two-subobjects
struct B1 {
  int f() { return 0; }
  static int f(int) { return 1; }
  int i;
};
struct B2 {
  int f(double) { return 2; }
};
struct I1: B1 { };
struct I2: B1 { };
struct D: I1, I2, B2 {
  using B1::f;
  using B2::f;
  int g() {
    if (f(0) != 1) return 1;          // Unambiguous (static)
    if (f(0.0) != 2) return 2;        // Unambiguous (only one B2)
    return 0;
  }
};
int main() {
  D d;
  return d.g();
}
