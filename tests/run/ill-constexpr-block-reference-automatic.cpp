// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.init]/2, /4: a constexpr block variable of reference type with static storage duration bound
// to an object with automatic storage duration is not constexpr-representable at namespace scope
int f() {
  int ax = 1;
  static constexpr int& r = ax;
  return r;
}
int main() { return f(); }
