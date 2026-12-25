// expect: exit 33
// A static data member is one variable, whose declaration in its class and definition at namespace
// scope share its key, member(class, name) ([class.static.data]/3, [basic.link]/5, /8): it is named in a
// member function and in another static data member's initializer before its definition. A member
// of a nested class is defined by a qualified name ([dcl.meaning.general]/3), a const one initialized
// in its class without an initializer ([class.static.data]/4). `a` is constant-initialized, before
// the dynamic initialization of `b` defined before it ([basic.start.static]/2).
extern "C" int putchar(int);
struct S {
  static int a;
  static int b;
  int get() const { return a + b; }
  static int twice() { return 2 * a; }
};
struct A {
  struct B {
    static int x;
    static const int y = 5;
  };
  static int f() { return B::x; }
};
struct R {
  static const int& r;
};
int S::b = S::a + 1;
int S::a = 10;
int A::B::x = 7;
const int A::B::y;
const int& R::r = 3;
int main() {
  const int* p = &A::B::y;
  putchar('0' + S::b - S::a);
  putchar('0' + A::f());
  putchar('0' + R::r);
  putchar('\n');
  return S().get() + A::f() + *p + S::twice() - 20;
}
