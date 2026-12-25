// expect: undefined: unsequenced modification and access of an object [intro.execution]/10
// The argument's assignment is part of the evaluation of the right operand of +, not of the
// called function's body ([intro.execution]/11, /12), so it is unsequenced with the read of i
// in the left operand, under either order of the operands.
int id(int v) { return v; }
int main() {
  int i = 1;
  return i + id(i = 2);
}
