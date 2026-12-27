// expect: exit 2
// [expr.const.init]/7, [expr.eq]/5, [conv.bool], [expr.mptr.oper]/2: constexpr pointers to data members read in
// constant expressions: copied, compared, converted to bool, applied to constant objects, and after the implicit
// conversion to a pointer to member of a derived class ([conv.mem]/2)
struct S { int a; int b; };
struct D : S { int c; };
constexpr int S::* pm = &S::b;
constexpr int S::* pm2 = pm;
constexpr int S::* pn = nullptr;
static_assert(pm == &S::b && pm != &S::a && pm && pm2 == pm);
static_assert(!pn && pn == nullptr && pn != pm);
constexpr S s{1, 2};
static_assert(s.*pm == 2 && (&s)->*pm == 2);
constexpr int D::* pd = pm;
constexpr D d{{1, 2}, 3};
static_assert(pd == &D::b && d.*pd == 2 && d.*pm == 2);
constexpr bool bb = pm;
static_assert(bb);
int main() { return s.*pm; }
