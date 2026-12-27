// expect: exit 6
// [stmt.for]/1, [dcl.constexpr]/6: a constexpr variable in a for statement's init-statement
int main() {
  int r = 0;
  for (constexpr int n = 3; r < n * 2; r++) { }
  return r;
}
