// expect: ill-formed
// [dcl.enum]/6: an enumeration whose underlying type is not fixed is incomplete until the closing
// brace of its enum-specifier; [expr.sizeof]/1: sizeof is not applied to an incomplete type.
int main() {
  enum E { a = sizeof(E) };
  return a;
}
