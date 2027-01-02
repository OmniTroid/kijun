// expect: exit 0
// [expr.const.core], [expr.const.init] (S90): rvalue references in constant evaluation: parameters, results, casts of
// constexpr objects and temporaries, a local rvalue reference to a temporary modified, a constexpr reference to const
struct S { int v; };
constexpr int f(int&& x) { return x; }
constexpr int&& g(int&& x) { return static_cast<int&&>(x); }
constexpr int h() { return g(4) + 1; }
constexpr int k() { int&& r = 4; r += 1; return r; }
constexpr int m(int&& x) { return x * 2; }
constexpr int n() { int i = 3; return m(static_cast<int&&>(i)); }
constexpr int c = 3;
constexpr S s{4};
constexpr const S&& rs = static_cast<const S&&>(s);
constexpr const int&& rc = 3;
static_assert(f(2) == 2);
static_assert(h() == 5);
static_assert(static_cast<const int&&>(c) == 3);
static_assert(static_cast<S&&>(S{4}).v == 4);
static_assert(k() == 5);
static_assert(n() == 6);
static_assert(rs.v == 4);
static_assert(rc == 3);
int main() { return f(2) + h() + k() + n() - 18; }
