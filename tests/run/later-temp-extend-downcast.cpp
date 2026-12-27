// expect: not in the reference yet
// [class.temporary]/6: a static_cast to a reference to a derived class of a temporary expression refers to its complete
// object, which is extended; the typed tree does not tell it from `*static_cast<const D*>(&x)` (MODEL.md 14)
struct B { int b; };
struct D : B { int d; };
int main() { const D& r = static_cast<const D&>(static_cast<const B&>(D{{1}, 2})); return r.d - 2; }
