// expect: ill-formed
// [expr.static.cast]/10: a pointer past the end of the B subobject points to no B, so its downcast is undefined
struct B { int b; };
struct D : B { int d; };
D d;
constexpr D* q = static_cast<D*>(static_cast<B*>(&d) + 1);
int main() { return 0; }
