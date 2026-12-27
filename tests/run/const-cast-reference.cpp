// expect: exit 21
// [expr.const.cast]/4: lvalues of a scalar, a class, an array element and a member, of non-const objects through
// const access paths, to lvalues of the non-const types; the modifications are defined ([dcl.type.cv]/4)
struct S { int a; int b; };
int main() {
  int x = 1;
  S s{2, 3};
  int arr[2] = {4, 5};
  const int& rx = x;
  const S& rs = s;
  const int* pa = arr;
  const_cast<int&>(rx) = 10;
  const_cast<S&>(rs).a = 4;
  const_cast<int&>(pa[1]) = 6;
  const_cast<int&>(rs.b) += 1;
  return x + s.a + arr[1] + s.b - 3;
}
