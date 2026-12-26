// expect: exit 0
// [class.base.init]/6, /12: a delegating constructor's target runs, then its body, the object's
// initialization being complete when the target returns; MODEL.md 9.1 [I]: the object is still under
// construction in the delegating constructor's body, so a base class subobject constructed by a
// delegating constructor calls its own member functions there, also virtual ones, which run its final
// overriders ([class.cdtor]/4), before the derived class's later bases are initialized. Output shows the
// order.
extern "C" int putchar(int);
struct B {
  int v;
  B(int x) : v(x) { putchar('t'); }
  B() : B(1) { putchar(get()); f(); this->f(); }
  char get() { return 'a' + v; }
  virtual void f() { putchar('B'); }
  virtual ~B() {}
};
struct C { C(int k) { putchar('0' + k); } };
struct D : B, C {
  D() : C(2) { putchar(get()); f(); }
  D(int k) : D() { putchar('0' + k); f(); }
  void f() override { putchar('D'); }
};
int main() { D d(5); putchar('\n'); B b; putchar('\n'); return 0; }
