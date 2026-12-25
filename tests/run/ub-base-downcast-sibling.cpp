// expect: undefined
// [expr.static.cast]/10: the base class subobject of an object of another class derived from the base
struct B { int b = 1; }; struct D1 : B { int x = 2; }; struct D2 : B { int y = 3; }; int main() { D1 d; B* p = &d; D2* q = static_cast<D2*>(p); return q == nullptr; }
