// expect: undefined: control re-enters the declaration of a block variable with static storage duration recursively while it is being initialized [stmt.dcl]/3
// [stmt.dcl]/3, its example: control re-enters the declaration of s recursively while s is being
// initialized. GCC's binary aborts (its guard detects it); Clang's does not diagnose it.
int foo(int i) {
  static int s = foo(2 * i);
  return i + 1;
}
int main() { return foo(1); }
