// expect: exit 5
// [expr.new]/3, /11 (S64): `new int*[2]` is an array of two pointers, its result a pointer to int*
int main() {
  int a = 2, b = 3;
  int** p = new int*[2]{&a, &b};
  int v = *p[0] + *p[1];
  delete[] p;
  return v;
}
