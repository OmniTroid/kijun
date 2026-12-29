// expect: not in the reference yet
// [expr.const.core]/2, [expr.const.init]/3: a constexpr function returning a pointer into an object with static storage
// duration (slice 2; S52 stops)
constexpr int a[3] = {1, 2, 3};
constexpr const int* at(int i) { return a + i; }
static_assert(*at(2) == 3);
int main() { return 0; }
