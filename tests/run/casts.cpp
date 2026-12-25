// expect: exit 15
// [expr.static.cast], [expr.cast], [expr.type.conv], [conv.bool]
int main() {
  int r = 0;
  if (static_cast<unsigned char>(257) == 1) r += 1;
  if ((signed char)200 == -56) r += 2;
  if (int(3) + bool(5) == 4) r += 4;
  int x = 9;
  void* v = &x;
  int* p = static_cast<int*>(v);
  if (*p == 9) r += 8;
  return r;
}
