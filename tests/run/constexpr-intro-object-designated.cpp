// expect: exit 1
// [intro.object]/12's example `v2`: `constexpr A v2{.i=1};`, the constituent values are {v2.i}
struct A {
  struct X { int i; int j; };
  struct Y { X x1; X x2; };
  union { int i; int arr[4]; Y y; };
};
constexpr A v2{.i=1};
static_assert(v2.i == 1);
int main() { return v2.i; }
