// expect: ill-formed
// [expr.dynamic.cast]/10's example, [expr.cast]/4, [expr.static.cast]/10: `(E*)ap` casts from the virtual
// base class A, which is ill-formed
class A { virtual void f() {} };
class B { virtual void g() {} };
class D : public virtual A, private B { };
class E : public D, public B { };
class F : public E, public D { };
int main() { F f; A* ap = &f; E* ep = (E*)ap; return ep != nullptr; }
