// expect: exit 1
// [conv.ptr]/3, [basic.start.static]/2: S21's [I] (MODEL.md 14), `B* S::p = &S::s;`, a static data member converted
// to a base class: constant initialization, before the dynamic initialization of x (S46; before, dynamic).
struct B { int b; };
struct S : B {
  int s0;
  static S s;
  static B* p;
};
int f();
int x = f();
S S::s;
B* S::p = &S::s;
int f() { return S::p == static_cast<B*>(&S::s); }
int main() { return x; }
