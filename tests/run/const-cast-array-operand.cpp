// expect: exit 2
// [expr.const.cast]/1: the array-to-pointer conversion is performed on an operand of array type
int main() {
  int a[2] = {1, 2};
  int* p = const_cast<int*>(a);
  const int* q = const_cast<const int*>(a);
  return p == q ? p[1] : 0;
}
