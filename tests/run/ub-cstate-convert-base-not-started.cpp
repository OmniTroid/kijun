// expect: undefined: a conversion to a base class through a base class subobject whose construction has not started [class.cdtor]/3
// [class.cdtor]/3: in X's mem-initializer for W, the conversion of X* to B* goes through X's base class C,
// derived from B, whose construction has not started (W comes first, [class.base.init]/15). No virtual
// base class and no polymorphic class: the construction states say it (MODEL.md 9.1). Clang and GCC do
// not diagnose it at run time.
struct B { int b; B() : b(1) {} };
struct C : B { C() {} };
struct W { B* p; W(B* q) : p(q) {} };
struct X : W, C { X() : W((B*)this) {} };
int main() { X x; return x.p->b; }
