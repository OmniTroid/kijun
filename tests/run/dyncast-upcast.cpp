// expect: exit 0
// [expr.dynamic.cast]/4: a cast to a pointer to a base class is the implicit conversion, its example
// (`B* bp = dynamic_cast<B*>(dp);` is `B* bp = dp;`) with classes that are not polymorphic (/5 does not
// apply); to a private base class in a member of the derived class, where it is accessible
// ([class.access.base]/4); to a virtual base class reached by two paths, one subobject; /3: to the same
// class with more qualification, and with a top-level const ([expr.type]/2)
extern "C" int putchar(int);
struct B { int b = 1; };
struct D : B { int d = 2; };
void foo(D* dp) {
  B*  bp = dynamic_cast<B*>(dp);    // equivalent to B* bp = dp;
  putchar('0' + bp->b);
}
struct PA { int a = 3; };
struct PD : private PA { PA* get() { return dynamic_cast<PA*>(this); } };
struct V { int v = 5; };
struct VA : virtual V { };
struct VB : virtual V { };
struct VD : VA, VB { };
int main() {
  D d; foo(&d);
  putchar(dynamic_cast<B*>(&d) == static_cast<B*>(&d) ? 'y' : 'n');
  PD pd; putchar('0' + pd.get()->a);
  VD vd; V* p = dynamic_cast<V*>(&vd); const V* q = dynamic_cast<const V*>(static_cast<VB*>(&vd));
  putchar('0' + p->v); putchar(p == q ? 'y' : 'n');
  D* const cp = &d;
  putchar(dynamic_cast<D* const>(cp) == &d ? 'y' : 'n');
  putchar(dynamic_cast<const D*>(cp) == &d ? 'y' : 'n');
  putchar('\n'); return 0;
}
