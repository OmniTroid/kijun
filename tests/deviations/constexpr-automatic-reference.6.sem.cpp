// expect: exit 3
// [expr.const.init]/2, /3, [expr.add]/4, [dcl.constexpr]/6: a constexpr pointer at block scope to an element of an
// automatic array of the same function, by pointer arithmetic (S50; since S41 called ill-formed, the arithmetic taken for
// undefined)
int main() {
  constexpr int a[2]{};
  constexpr const int* p = a + 1;
  return p == &a[1] ? 3 : 0;
}
