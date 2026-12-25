// expect: exit 9
// expect rtl: exit 7
// [intro.execution]/12: the executions of f and g do not interleave, so their accesses to n
// are indeterminately sequenced, not undefined: n is (1*2+1)*3 or 1*3*2+1.
int n = 1;
int f() { n = n * 2 + 1; return 0; }
int g() { n = n * 3; return 0; }
int main() {
  int r = f() + g();
  return n + r;
}
