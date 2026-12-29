// expect: exit 5
// [dcl.constexpr]/6, [expr.const.init]/4: a constexpr block variable of reference type with static storage duration bound to
// a temporary, which has static storage duration ([class.temporary]/6), usable in constant expressions
int f() {
  static constexpr const int& r = 5;
  static_assert(r == 5);
  return r;
}
int main() { return f(); }
