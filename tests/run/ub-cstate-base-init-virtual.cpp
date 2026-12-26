// expect: undefined: a member function called before the mem-initializers for base classes have completed [class.base.init]/18
// [class.base.init]/18 through a virtual call: in D's mem-initializer for its second base class C, `f()`
// is `(*this).f()` for the D under construction, before the mem-initializer for C has completed. D shares
// the record of the dynamic type of its primary base class B, which holds B constructed (MODEL.md 9.1);
// before S19 both tools stopped there with an internal error. Clang and GCC run D's final overrider.
struct B { int b = 1; virtual int f() { return b; } };
struct C { int c; C(int x) : c(x) {} };
struct D : B, C { D() : C(f()) {} int f() override { return 2; } };
int main() { D d; return d.c; }
