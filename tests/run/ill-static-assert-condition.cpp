// expect: ill-formed
// [stmt.pre]/1: a condition is an expression or a declaration of a variable, not a static_assert-declaration
int main() {
  if (static_assert(true)) { }
  return 0;
}
