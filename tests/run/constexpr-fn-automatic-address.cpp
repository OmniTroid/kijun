// expect: exit 3
// [expr.const.core]/2, [expr.const.init]/2, [stmt.switch]/2: within a function body, constant expressions whose
// evaluation calls a constexpr function with the address of, or a reference to, an automatic constexpr variable of the
// enclosing function: the object, whose lifetime did not begin within the evaluation, is usable in constant expressions,
// and the results are integers, so no address crosses the boundary
constexpr int get(const int* p) { return *p; }
constexpr int getr(const int& p) { return p; }
constexpr const int* id(const int* p) { return p; }
int main() {
  constexpr int x = 3;
  static_assert(get(&x) == 3);
  static_assert(getr(x) == 3);
  static_assert(id(&x) == &x);
  constexpr int v = get(&x);
  constexpr bool b = id(&x) == &x;
  switch (3) { case get(&x): return v + b - 1; }
  return 0;
}
