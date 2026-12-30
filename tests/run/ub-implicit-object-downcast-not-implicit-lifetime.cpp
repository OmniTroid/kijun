// expect: undefined
// [expr.static.cast]/11, [intro.object]/13 (S71; before, a stop): a static_cast to a derived class that is not an implicit-lifetime
// class (a user-provided constructor, no trivial eligible one: its copy constructor is user-provided too) of a pointer to the
// start of storage holding no object: no object of the derived class is created implicitly, so the pointer does not point to
// a base class subobject of one
struct B { int b; };
struct D : B { D() {} D(const D&) {} };
int main() { B* b = static_cast<B*>(operator new(sizeof(D))); D* d = static_cast<D*>(b); (void)d; operator delete(b); return 0; }
