// expect: exit 127
// [conv.prom]/1, /5: a value read from a bit-field promotes to int if int can represent all the
// values of its width, else to unsigned int if that can; [dcl.init.list]/7.4: initializing from a
// bit-field narrower than its type whose values fit is not narrowing
struct S { unsigned u : 8; long l : 4; unsigned long ul : 40; unsigned u32 : 32; unsigned long long ull : 7; int i32 : 32; };
int main() {
  int r = 0;
  S s{};
  if (s.u - 1 < 0 && sizeof(+s.l) == sizeof(int) && sizeof(s.ull + 0) == sizeof(int)) r += 1;
  if (sizeof(+s.u32) == sizeof(unsigned) && s.u32 - 1 > 0 && s.i32 - 1 < 0) r += 2;
  if (sizeof(s.ul + 0) == sizeof(unsigned long)) r += 4;
  s.ul = (1ul << 40) - 1;
  if (s.ul + 1 == (1ul << 40)) r += 8;
  s.u = 0;
  if (++s.u - 2 < 0 && (--s.u, s.u) == 0) r += 16;
  if ((s.u = 0) - 5 < 0 && (s.ul, s.u) - 5 < 0 && (s.u += 1) - 5 < 0) r += 32;
  int x{s.u};
  signed char z{s.l};
  if (x == 1 && z == 0) r += 64;
  return r;
}
