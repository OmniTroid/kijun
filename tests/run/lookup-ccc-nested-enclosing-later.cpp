// expect: exit 7
// [class.mem.general]/7: a complete-class context of a nested class is one of the enclosing class, so
// the body of a member of a nested class finds a member type of the enclosing class declared later
struct O {
  struct I { int f() { T t = 3; return t + k; } };
  typedef int T;
  static const int k = 4;
};
int main() { O::I i; return i.f(); }
