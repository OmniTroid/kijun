// expect: exit 0
// expect rtl: exit 0
// [expr.call]/8: the initializations of the parameters are indeterminately sequenced, so the
// output is "ab" or "ba"; the reference prints "ab" with --order ltr and "ba" with --order rtl,
// and a compiler's binary must print one of them (GCC on x86-64 prints "ba", Clang "ab").
extern "C" int putchar(int);
int p(int c) { putchar(c); return c; }
int two(int a, int b) { return a - b; }
int main() {
  two(p('a'), p('b'));
  putchar('\n');
  return 0;
}
