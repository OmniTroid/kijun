// expect: ill-formed
// [expr.dynamic.cast]/4, /10's example: `dynamic_cast<B*>(&d)` with B a private base of D is ill-formed,
// not a run-time check
class A { virtual void f() {} };
class B { virtual void g() {} };
class D : public virtual A, private B { };
int main() { D d; B* bp = dynamic_cast<B*>(&d); return bp != nullptr; }
