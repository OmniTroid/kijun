// expect: exit 8
// [expr.const.core]/2, [expr.const.init]/3: constexpr functions returning pointers and references into objects with
// static storage duration: dereferenced in the evaluation, a past-the-end pointer returned and compared, a constexpr
// pointer variable and a constexpr reference initialized by a call and read later (their values those of the constant
// mode, crossing the boundary; S53; before, a stop)
constexpr int a[3] = {1, 2, 3};
constexpr const int* at(int i) { return a + i; }
constexpr const int* end() { return a + 3; }
constexpr const int& ref(int i) { return a[i]; }
static_assert(*at(2) == 3);
static_assert(end() == a + 3 && end() - at(0) == 3 && at(3) == end());
static_assert(&ref(1) == at(1) && ref(0) == 1);
constexpr const int* p = at(1);
static_assert(*p == 2 && p[1] == 3 && p == &a[1]);
constexpr const int& r = ref(2);
static_assert(r == 3 && &r == a + 2);
const int* q = end();
int main() { return *p + r + (q - p) + (q == a + 3); }
