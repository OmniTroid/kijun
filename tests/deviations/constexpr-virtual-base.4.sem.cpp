// expect: exit 0
// [expr.dynamic.cast]/9, /10's example in constant expressions: with `D : public virtual A, private B`, casts from the
// private base class subobject fail, as does a cast from A to B; the cast of `&d` to A is the implicit conversion
// ([expr.dynamic.cast]/4); in F, with two D subobjects, a cast from A to D fails and to E succeeds (S50)
class A { virtual void f() const {} };
class B { virtual void g() const {} };
class D : public virtual A, private B { };
class E : public D, public B { };
class F : public E, public D { };
constexpr D d{};
constexpr const B* bp = (const B*)&d;
constexpr const A* ap = &d;
static_assert(dynamic_cast<const D*>(bp) == nullptr);
static_assert(dynamic_cast<const A*>(bp) == nullptr);
static_assert(dynamic_cast<const B*>(ap) == nullptr);
static_assert(dynamic_cast<const A*>(&d) == ap);
constexpr F f{};
constexpr const A* fap = &f;
static_assert(dynamic_cast<const D*>(fap) == nullptr);
static_assert(dynamic_cast<const E*>(fap) == static_cast<const E*>(&f));
int main() { return 0; }
