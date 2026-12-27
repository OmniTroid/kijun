// expect: exit 0
// [conv.ptr]/3, [expr.static.cast]/10, [expr.eq]/4, [expr.type]/3: constexpr pointers and references to base class
// subobjects of static objects, compared in static_assert-declarations: `&d` converted to the composite pointer type
// `B*` is `p`, pointers into two complete objects are unequal, and the downcast gives `&d` back (S46).
struct A { int a; };
struct B { int b; };
struct D : A, B { int d; };
D d, e;
constexpr B* p = &d;
static_assert(p == &d);
static_assert(static_cast<B*>(&d) != static_cast<B*>(&e));
static_assert(static_cast<D*>(p) == &d);
constexpr const B& rb = d;
static_assert(&rb == p);
constexpr D* q = static_cast<D*>(p);
static_assert(q == &d);
static_assert(&static_cast<const D&>(rb) == &d);
int main() { return 0; }
