// expect: exit 3
// [expr.const.init]/4, /5 (its rsa): a block variable of reference type with static storage duration bound to an object with
// automatic storage duration is not constant-initialized (not constexpr-representable at namespace scope), so it is
// dynamically initialized the first time control passes through its declaration
int f(int k) {
  int ax = k;
  static int& rsa = ax;
  return k;
}
int main() { return f(3); }
