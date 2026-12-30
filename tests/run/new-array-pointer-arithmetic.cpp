// expect: exit 7
// [expr.new]/11, [expr.add]/4, /5 (S64): the result points to the initial element of the array object; pointer arithmetic
// and differences within it, to one past its end
int main() {
  int n = 4;
  int* p = new int[n]{1, 2, 3, 4};
  int* e = p + n;
  int v = static_cast<int>(e - p) + *(e - 1) - p[1] + (p + 2 < e);
  delete[] p;
  return v;
}
