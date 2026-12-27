// expect: exit 0
// [dcl.pre]/1, /13: static_assert-declarations at namespace scope, with and without a static_assert-message; a
// true condition makes the declaration have no effect
static_assert(sizeof(int) == 4);
static_assert(1 + 1 == 2, "arithmetic");
namespace N {
  const int k = 3;
  static_assert(k == 3, "a const integer with a constant initializer");
}
static_assert(N::k * 2 == 6);
int main() { return 0; }
