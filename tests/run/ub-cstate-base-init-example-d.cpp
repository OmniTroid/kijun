// expect: undefined: a member function called before the mem-initializers for base classes have completed [class.base.init]/18
// [class.base.init]/18, the second half of its example: in D(), `C(f())` calls B::f, of the base class
// subobject B already initialized, for the D under construction before its base class C is
// initialized; `i(f())` would be well-defined. B's own constructor is defined here (its mem-initializers
// are in the other test). Clang and GCC do not diagnose it at run time.
class A {
public:
  A(int) {}
};
class B : public A {
  int j;
public:
  int f() { return 3; }
  B() : A(0), j(f()) {}
};
class C {
public:
  C(int) {}
};
class D : public B, C {
  int i;
public:
  D() : C(f()), i(f()) {}
};
int main() { D d; return d.f(); }
