// expect: exit 1
// [stmt.ambig]/1: `T(x) = 5;` is a declaration of a new `x` in the inner block, not an assignment
typedef int T;
int main() {
  int x = 1;
  { T(x) = 5; x = x + 1; }
  return x;
}
