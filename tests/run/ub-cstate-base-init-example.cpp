// expect: undefined: a member function called before the mem-initializers for base classes have completed [class.base.init]/18
// [class.base.init]/18, its example (definitions added): in B(), `A(f())` calls B::f before the base
// class A is initialized; `j(f())` would be well-defined. Not polymorphic, so no record of the dynamic
// type says it: the construction states do (MODEL.md 9.1). Clang and GCC do not diagnose it at run time.
class A {
public:
  A(int) {}
};
class B : public A {
  int j;
public:
  int f() { return 2; }
  B() : A(f()), j(f()) {}
};
int main() { B b; return b.f(); }
