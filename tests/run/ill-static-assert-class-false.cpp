// expect: ill-formed
// [dcl.pre]/13, [class.mem.general]/1: a failed static_assert-declaration in a member-specification
struct S {
  static const int n = 2;
  static_assert(n == 3, "n is two");
};
int main() { return 0; }
