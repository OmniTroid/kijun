// expect: undefined
// [expr.static.cast]/11: a pointer to a base class object that is not a base class subobject of an object of the derived class
struct B { int b = 1; }; struct D : B { int d = 2; }; int main() { B b; D* p = static_cast<D*>(&b); return p == nullptr; }
