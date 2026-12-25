// expect: exit 15
// [expr.shift]
int main() {
  int r = 0;
  if ((1 << 31) < 0) r += 1;                // defined since C++20: modulo 2^N
  if ((-8 >> 1) == -4) r += 2;              // arithmetic shift
  unsigned char c = 200;
  if ((c << 1) == 400) r += 4;              // promoted to int first
  if ((1u << 31) == 2147483648u) r += 8;
  return r;
}
