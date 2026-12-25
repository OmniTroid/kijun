// expect: exit 15
// [class.mem.general]/10, /11: a default member initializer of a nested class is a
// complete-class context of the enclosing class; they are used in declaration order
struct A {
  struct B { int x = 1; long w = sizeof(A); int y = K; };
  B b = B();
  int after = b.x + 1;
  static const int K = 5;
  long pad;
};
struct C {
  struct D {
    struct E { int e = sizeof(C) > 0; } e;
    int d = e.e + 1;
  };
  D d;
};
int main() {
  int r = 0;
  A a;
  if (a.b.x == 1 && a.b.y == 5) r += 1;
  if (a.after == 2) r += 2;
  if (a.b.w == sizeof(A)) r += 4;
  C c;
  if (c.d.d == 2 && c.d.e.e == 1) r += 8;
  return r;
}
