// expect: undefined: a virtual function called through an object expression that refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it [class.cdtor]/4
// [class.cdtor]/4, its whole example (definitions added, each printing its letter): in B's constructor,
// run for D's base class subobject, `f()` calls V::f, `g()` and `v->g()` call B::g, and `a->f()` is
// undefined: `a` points to D's base class subobject A, a sibling of B, not B or one of its bases. A's
// record of the dynamic type holds A, constructed; the construction states say which object is under
// construction (MODEL.md 9.1). Clang and GCC print "vbbv".
extern "C" int putchar(int);
struct V {
  virtual void f() { putchar('v'); }
  virtual void g() { putchar('V'); }
};
struct A : virtual V {
  virtual void f() { putchar('a'); }
};
struct B : virtual V {
  virtual void g() { putchar('b'); }
  B(V*, A*);
};
struct D : A, B {
  virtual void f() { putchar('d'); }
  virtual void g() { putchar('D'); }
  D() : B((A*)this, this) { }
};
B::B(V* v, A* a) {
  f();              // calls V::f, not A::f
  g();              // calls B::g, not D::g
  v->g();           // v is base of B, the call is well-defined, calls B::g
  a->f();           // undefined behavior: a's type not a base of B
}
int main() { D d; putchar('\n'); return 0; }
