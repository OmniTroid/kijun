// expect: exit 127
// [expr.add], [expr.unary.op], [expr.sub], [expr.rel], [expr.eq]
int main() {
  int a[5];
  for (int i = 0; i < 5; ++i) a[i] = i + 1;
  int r = 0;
  int* p = a;
  int* e = a + 5;                           // one past the end is a valid pointer
  if (e - p == 5) r += 1;
  if (*(p + 2) == 3) r += 2;
  if (2[a] == 3) r += 4;                    // E1[E2] is *((E1)+(E2))
  if (p < e) r += 8;
  int x = 0;
  int* q = &x;
  *q = 7;
  if (x == 7) r += 16;
  int* n = nullptr;
  if (n == 0 && !n) r += 32;
  const int* cp = a;                        // qualification conversion
  if (*cp == 1) r += 64;
  return r;
}
