// expect: exit 255
// [expr.sizeof]
int main() {
  int r = 0;
  int a[10];
  if (sizeof(char) == 1) r += 1;
  if (sizeof(int) == 4) r += 2;
  if (sizeof(long) == 8) r += 4;
  if (sizeof(int*) == 8) r += 8;
  if (sizeof a == 40) r += 16;
  if (sizeof(a) / sizeof(a[0]) == 10) r += 32;
  if (sizeof(short) == 2 && sizeof(long long) == 8) r += 64;
  if (sizeof(bool) == 1 && sizeof(wchar_t) == 4 && sizeof(char16_t) == 2) r += 128;
  return r;
}
