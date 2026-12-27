// expect: exit 0
// [expr.const.core]/2, [expr.add]/4: the pointer members of class temporaries in constant expressions: null pointer
// values (written and value-initialized), pointers into arrays and their arithmetic, into string literal objects, and
// constexpr variables and copies whose pointers come from them (S49)
int a[3] = {1, 2, 3};
int g;
struct S { int* p; int n; };
struct C { const char* s; };
static_assert(S{nullptr, 1}.p == nullptr && !S{}.p && S{}.p == nullptr);
static_assert(S{a + 1, 0}.p == &a[1] && S{a, 0}.p + 2 == a + 2);
static_assert(S{&a[0], 0}.p != S{&a[1], 0}.p);
static_assert(*C{"ab"}.s == 'a');
constexpr int* q = S{&g, 1}.p;
constexpr S s = S{&g, 1};
constexpr S t = true ? S{&g, 2} : S{nullptr, 3};
static_assert(q == &g && s.p == &g && t.p == &g && t.n == 2);
struct P { const int* p; };
int main() { static const int b = 4; constexpr const int* r = P{&b}.p; return *r - 4; }
