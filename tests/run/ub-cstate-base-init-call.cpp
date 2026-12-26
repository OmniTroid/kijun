// expect: undefined: a member function called before the mem-initializers for base classes have completed [class.base.init]/18
// [class.base.init]/18 for a class that is not polymorphic: `f()` is `(*this).f()` for the B under
// construction, called in its ctor-initializer before the mem-initializer for its base class A has
// completed (MODEL.md 9.1). Clang and GCC do not diagnose it at run time.
struct A { int v; A(int x) : v(x) {} int f() { return 1; } };
struct B : A { B() : A(f()) {} };
int main() { B b; return b.v; }
