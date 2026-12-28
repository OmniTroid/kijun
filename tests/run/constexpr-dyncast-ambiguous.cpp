// expect: exit 0
// [expr.dynamic.cast]/9: with two A subobjects in the most derived object, a cast from one of them to the most derived
// class succeeds (only one M object is derived from it), a cross-cast to A fails (ambiguous), a cast from a private base
// class subobject fails (not public), in constant expressions (S50)
struct A { virtual void f() const {} int a = 0; };
struct L : A { };
struct R : A { };
struct M : L, R { };
struct N { virtual void g() const {} };
struct X : M, N { };
constexpr X x{};
constexpr const A* pa = static_cast<const L*>(&x);
constexpr const N* pn = &x;
static_assert(dynamic_cast<const X*>(pa) == &x);
static_assert(dynamic_cast<const R*>(pa) == static_cast<const R*>(&x));
static_assert(dynamic_cast<const void*>(pa) == &x);
static_assert(dynamic_cast<const A*>(pn) == nullptr);
static_assert(dynamic_cast<const L*>(pn) == &x);
struct P { virtual void g() const {} };
struct Q { virtual void h() const {} };
struct S : private P, public Q { };
constexpr S s{};
constexpr const Q* pq = &s;
constexpr const P* pp = (const P*)&s;
static_assert(dynamic_cast<const P*>(pq) == nullptr);
static_assert(dynamic_cast<const S*>(pp) == nullptr);
static_assert(dynamic_cast<const Q*>(pp) == nullptr);
static_assert(dynamic_cast<const void*>(pp) == &s);
int main() { return 0; }
