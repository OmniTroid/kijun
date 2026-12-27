// expect: exit 0
// [dcl.pre]/1, [stmt.dcl]/1: a static_assert-declaration is a block-declaration; it is not evaluated at run time
int main() {
  static_assert(1 + 1 == 2, "ok");
  const int n = 4;
  static_assert(n == 4);
  for (int i = 0; i < 2; i++) {
    static_assert(sizeof(i) == sizeof(int), "in a loop body");
  }
  if (n == 4) static_assert(true);
  return 0;
}
