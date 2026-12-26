// expect: undefined: a glvalue for an object outside its lifetime converted to a virtual base class or a base class of one [basic.life]/8
// [class.cdtor]/1, its second example: in Y(), `&x.j` refers to the member j of the virtual base class W
// of the member x before x's construction has begun. The conversion of x to W is checked first, by the
// record of x's dynamic type (a class with a virtual base class has one), which [basic.life]/8 also makes
// undefined (a glvalue for an object outside its lifetime, not under construction, bound to a virtual
// base class): MODEL.md 9.1 keeps that message. Clang and GCC do not diagnose it at run time.
struct W { int j; };
struct X : public virtual W { };
struct Y {
  int* p;
  X x;
  Y() : p(&x.j) {}
};
int main() { Y y; return 0; }
