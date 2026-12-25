// expect: undefined: unsequenced modification and access of an object [intro.execution]/10
// [intro.execution]/10: the modification is detected whichever operand is evaluated first, here
// with the modification on the right.
int main() {
  int i = 0;
  return i + (i = 1);
}
