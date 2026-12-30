// expect: exit 32
// [expr.new]/1, /7, /8, /11, /24 (S64): array new-expressions of each form: default-initialized and then assigned, `()`
// (each element value-initialized), a braced-init-list with fewer elements (the rest copy-initialized from an empty
// initializer list), an array of unknown bound (its bound the number of initial elements), a string-literal (its
// terminating '\0' counted), the parenthesized nofun-type-id of an array type, `::new` with `::delete[]`, and a comma
// expression as the bound (the noptr-new-declarator's `expression`)
int main() {
  int r = 0;
  int* a = new int[3]; a[0] = 1; a[1] = 2; a[2] = 3; r += a[0] + a[1] + a[2]; delete[] a;
  int* b = new int[3](); r += b[0] + b[1] + b[2]; delete[] b;
  int* c = new int[3]{1, 2}; r += c[0] + c[1] + c[2]; delete[] c;
  int* d = new int[]{4, 5, 6}; r += d[2]; delete[] d;
  char* e = new char[]{"ab"}; r += e[2] + (e[1] == 'b'); delete[] e;
  char* f = new char[4]{"ab"}; r += f[3] + (f[0] == 'a'); delete[] f;
  int* g = new (int[2]){7, 8}; r += g[1] - g[0]; delete[] g;
  int* h = ::new int[2]{9, 10}; r += h[1]; ::delete[] h;
  int x = 1, y = 2;
  int* i = new int[x, y]{3, 4}; r += i[1]; delete[] i;
  return r;
}
