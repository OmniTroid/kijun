// expect: exit 0
// [expr.const.core]/2, [dcl.pre]/13, [class.temporary]/1, /4: class temporaries whose lifetime begins within the
// evaluation of a static_assert's condition: aggregate initialization, value-initialization, nested members, aggregate
// bases, a union's active member, prvalue conditionals and commas, .*, subscripts, copies of a constexpr object
struct S { int v; int w; };
struct M { int a; int b; };
struct N { M m; int c; };
struct B { int u; };
struct D : B { int w; };
union U { int a; long b; };
struct A { int a[3]; };
constexpr S s{8, 9};
constexpr int S::* pm = &S::w;
constexpr int D::* pd = &D::w;
constexpr int B::* pb = &B::u;
static_assert(S{3}.v == 3);
static_assert(S{3}.w == 0);
static_assert(S{}.v == 0 && S().w == 0);
static_assert(N{{1, 2}, 3}.m.b == 2 && N{{1, 2}, 3}.c == 3);
static_assert(D{{4}, 2}.u == 4 && D{{4}, 2}.w == 2);
static_assert(U{3}.a == 3 && U{.b = 5}.b == 5);
static_assert((true ? S{1} : S{2}).v == 1 && (false ? S{1} : S{2}).v == 2);
static_assert(D{{4}, 2}.w + (true ? S{1} : S{2}).v == 3);
static_assert((S{1}, S{2}).v == 2);
static_assert((S{1}, 4) == 4);
static_assert(S{1, 6}.*pm == 6 && D{{4}, 2}.*pd == 2 && D{{4}, 2}.*pb == 4);
static_assert(A{{1, 2}}.a[1] == 2 && A{{1, 2}}.a[2] == 0);
static_assert(S(s).v == 8 && S(s).w == 9);
static_assert((&static_cast<const S&>(S{1, 2}))->w == 2);
static_assert(static_cast<const S&>(S{7}).v == 7);
int main() { return 0; }
