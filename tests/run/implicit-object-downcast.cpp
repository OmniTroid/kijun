// expect: exit 0
// [expr.static.cast]/11, [intro.object]/13, /14 (S71; before, a stop): a static_cast from a pointer to a base class to the start of
// storage operator new returned to a pointer to the derived class: implicit object creation's choice of an object of the derived
// class there, whose base class subobject the pointer points to
struct B { int b; };
struct D : B { int get() { return b * 2; } };
int main() { B* b = static_cast<B*>(operator new(sizeof(D))); D* d = static_cast<D*>(b); d->b = 3; int r = d->get(); operator delete(b); return r - 6; }
