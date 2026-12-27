// expect: exit 21
// [stmt.dcl]/3: two static anonymous unions of a block, and one in a loop, each initialized once
int f() {
  static union { int a = 1; };
  static union { int b = 10; };
  int r = 0;
  for (int i = 0; i < 3; i++) { static union { int c = 0; }; c += i; r = c; }
  return ++a + ++b + r;
}
int main() { f(); return f(); }
