// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [basic.life]/7: D's member m is destroyed before its base class subobject B ([class.dtor]/13), so in
// B's destructor the call through the pointer to m is for an object whose destruction has completed. M is
// not polymorphic: the construction states say it (MODEL.md 9.1). Clang and GCC do not diagnose it at run
// time.
struct M { int v = 3; ~M() { v = 0; } int get() { return v; } };
struct B { M* p = nullptr; int r = 0; ~B() { if (p) r = p->get(); } };
struct D : B { M m; D() { p = &m; } };
int main() { { D d; } return 0; }
