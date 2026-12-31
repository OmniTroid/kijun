// expect: exit 15
// [stmt.while]/2's note: the variable is destroyed and created with each iteration: a modification in the substatement does
// not carry to the next evaluation of the condition; [stmt.for]/1: the expression sees the iteration's variable
int main() {
  int s = 0, n = 3;
  while (int k = n--) { k *= 2; s += k; }
  int t = 0;
  for (int i = 0; int k = 2 - i; ++i, t += k) {}
  return s + t;
}
