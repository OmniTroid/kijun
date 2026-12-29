// expect: exit 7
// [expr.const.core]/2, /9: constexpr functions with parameters of pointer type in constant evaluations: pointers to
// constexpr globals and their elements (usable in constant expressions), pointer arithmetic and subscripts through the
// parameter, and the values in an enumerator, a case label and a constexpr variable read later (S53; before, a stop)
constexpr int a = 3;
constexpr int arr[4] = {1, 2, 3, 4};
constexpr int f(const int* p) { return *p; }
constexpr int sum(const int* p, int n) { int s = 0; for (int i = 0; i < n; i++) s += p[i]; return s; }
constexpr int last(const int* p, int n) { const int* q = p + n; return *--q; }
static_assert(f(&a) == 3);
static_assert(sum(arr, 4) == 10 && sum(arr + 1, 2) == 5);
static_assert(last(arr, 4) == 4 && f(&arr[1]) == 2);
enum E { e = sum(arr, 3) };
static_assert(e == 6);
constexpr int v = last(arr, 2) + f(&a);
static_assert(v == 5);
int main() {
  switch (2) {
    case f(&arr[1]): return v + f(&arr[1]);
  }
  return 0;
}
