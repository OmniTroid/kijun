// expect: exit 104
// [expr.new]/6, /11 (S64): `new int[n][3]` allocates an array of n arrays of 3 int, a prvalue of type pointer to int[3]
// (/11's note: `new int[i][10]` has type `int (*)[10]`); the later bound a constant-expression; an array delete expression
// deletes it ([expr.delete]/8: a possibly multidimensional array)
typedef int R[3];
int main() {
  int n = 2;
  R* m = new int[n][3]{{1, 2, 3}};
  m[1][2] = 100;
  int v = m[0][0] + m[0][2] + m[1][0] + m[1][2];
  delete[] m;
  return v;
}
