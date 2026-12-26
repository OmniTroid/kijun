// expect: exit 10
// [class.base.init]/18, the well-defined calls of its example: `j(f())` and `i(f())`, once all the
// mem-initializers for base classes have completed; and calls from the bodies (MODEL.md 9.1)
class A {
public:
  int a;
  A(int x) : a(x) {}
};
class B : public A {
  int j;
public:
  int f() { return a + 1; }
  B() : A(1), j(f()) {}
  int getj() { return j; }
};
class C {
public:
  int c;
  C(int x) : c(x) {}
};
class D : public B, C {
  int i;
public:
  D() : B(), C(4), i(f() + c) { i = i + f(); }
  int get() { return i + getj(); }
};
int main() { D d; return d.get(); }
