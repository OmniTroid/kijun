// expect: exit 13
// [expr.static.cast]/5, [dcl.init.ref]/5.4.2: a static_cast to const long& of a double prvalue and of an int lvalue
// converts to a temporary long, extended by the reference ([class.temporary]/6: obtained through a temporary
// materialization conversion; MODEL.md 14 [I]); the second does not refer to i
int i = 3;
int main() {
  const long& a = static_cast<const long&>(1.5);
  const long& b = static_cast<const long&>(i);
  i = 9;
  return a * 10 + b;
}
