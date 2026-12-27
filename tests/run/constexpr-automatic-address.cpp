// expect: exit 3
// [dcl.constexpr]/6, [expr.const.init]/2, /3: at block scope a constexpr pointer to an automatic variable of the
// same function, its address constexpr-representable there
int main() {
  static int g;
  constexpr int* p = &g;
  *p = 3;
  return g;
}
