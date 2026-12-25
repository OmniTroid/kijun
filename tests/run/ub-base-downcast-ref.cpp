// expect: undefined
// [expr.static.cast]/2: an lvalue of a base class that is not a base class subobject of an object of the derived class
struct B { int b = 1; }; struct D : B { int d = 2; }; int main() { B b; D& r = static_cast<D&>(b); return &r == nullptr; }
