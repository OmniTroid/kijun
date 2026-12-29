// expect: exit 6
// [expr.const.init]/2, /3, [dcl.constexpr]/6: a constexpr pointer and a constexpr reference at block scope, initialized by
// calls of constexpr functions with the address of, or a reference to, a block variable with static storage duration:
// constexpr-referenceable from every point, so the variables are constant-initialized
constexpr const int* id(const int* p) { return p; }
constexpr const int& idr(const int& p) { return p; }
int main() {
  static constexpr int x = 3;
  constexpr const int* q = id(&x);
  constexpr const int& r = idr(x);
  static_assert(q == &x && &r == &x);
  return *q + r;
}
