// expect: exit 7
// [dcl.init.ref]/5: references to a virtual base class bind to the shared subobject, of an lvalue and
// of a temporary
struct V { int v; };
struct A : virtual V { };
struct D : A { };
int main() { D d; D* pd = &d; A* pa = pd; V& rv = *pa; rv.v = 7; const V& cr = D(); return d.v + cr.v * 0; }
