// expect: exit 31
// [expr.pre.incr], [expr.post.incr], [expr.assign]
int main() {
  int r = 0;
  int i = 5;
  if (i++ == 5 && i == 6) r += 1;
  if (++i == 7) r += 2;
  if (i-- == 7 && --i == 5) r += 4;
  int a = 1, b = 2;
  a += b *= 3;                              // right to left
  if (a == 7 && b == 6) r += 8;
  (a = 3) = 4;                              // assignment yields an lvalue
  if (a == 4) r += 16;
  return r;
}
