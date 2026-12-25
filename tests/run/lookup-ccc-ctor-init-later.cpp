// expect: exit 11
// [class.mem.general]/7, [class.base.init]/2: a ctor-initializer is part of the function body, a
// complete-class context; members and member types declared later are found there
struct C {
  C() : a(sizeof(T)), b(k) { }
  int a, b;
  typedef long T;
  static const int k = 3;
};
int main() { C c; return c.a + c.b; }
