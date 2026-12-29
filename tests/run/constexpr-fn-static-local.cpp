// expect: exit 35
// [expr.const.core]/2: a control flow that passes through a declaration of a block variable with static storage
// duration is allowed when that variable is usable in constant expressions: the draft's example (`test`), and a static
// constexpr and a static const local read (S52)
constexpr char test() {
  static const int x = 5;
  static constexpr char c[] = "Hello World";
  return *(c + x);
}
static_assert(' ' == test());
constexpr int one() { static constexpr int k = 1; return k; }
constexpr int two() { static const int k = 2; return k; }
static_assert(one() + two() == 3);
int main() { return test() + one() + two(); }
