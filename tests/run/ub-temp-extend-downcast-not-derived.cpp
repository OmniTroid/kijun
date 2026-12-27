// expect: undefined
// [expr.static.cast]/2: the temporary B is not a base class subobject of an object of type D
struct B { int b; };
struct D : B { int d; };
int main() { const D& r = static_cast<const D&>(static_cast<const B&>(B{1})); return r.b; }
