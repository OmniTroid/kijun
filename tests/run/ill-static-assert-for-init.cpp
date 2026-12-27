// expect: ill-formed
// [stmt.pre]/1: an init-statement is an expression-statement, a simple-declaration or an alias-declaration, not a
// static_assert-declaration
int main() {
  for (static_assert(true); ; ) break;
  return 0;
}
