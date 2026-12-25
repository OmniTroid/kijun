// expect: undefined
// [expr.static.cast]/10: a member of class type is not a base class subobject
struct B { int b = 1; }; struct D : B { int d = 2; }; struct H { B m; int z; }; int main() { H h{}; D* p = static_cast<D*>(&h.m); return p == nullptr; }
