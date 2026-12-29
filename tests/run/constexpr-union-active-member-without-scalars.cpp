// expect: exit 62
// [intro.object]/12, [class.union.general]/2, [expr.const.core]/2: a union whose active member has no scalars (an empty
// class), as optional-like classes have it: its constexpr constructors make one member active, the empty one after the
// first. The constant objects record which (S57; before, an active member without scalars could not be told from the
// first member), in constexpr variables, class results, array elements and locals of a constexpr function
struct E {};
struct Opt {
  union { int v; E e; };
  bool has;
  constexpr Opt() : e(), has(false) {}
  constexpr Opt(int x) : v(x), has(true) {}
};
constexpr Opt make(int x) { if (x > 0) return Opt(x); return Opt(); }
constexpr int get(const Opt& o) { return o.has ? o.v : -1; }
constexpr Opt o1 = make(3);
constexpr Opt o0 = make(0);
static_assert(get(o1) == 3 && get(o0) == -1);
constexpr Opt arr[2] = {Opt(4), Opt()};
static_assert(get(arr[0]) == 4 && get(arr[1]) == -1);
constexpr int local() { Opt a(5); Opt b; return get(a) + get(b); }
static_assert(local() == 4);
// [basic.start.static]/2: the namespace-scope objects are constant-initialized, so the dynamic initialization of `y`
// before them reads their values
int f();
int y = f();
Opt a(5);
Opt b;
int f() { return (a.has ? a.v : 0) * 10 + (b.has ? 1 : 2); }
int main() { return get(o1) + get(o0) + get(arr[0]) + local() + y; }
