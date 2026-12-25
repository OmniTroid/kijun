// expect: exit 255
// [expr.assign]/7, [dcl.init.general]/16 (implementation-defined, MODEL.md section 14): a value a
// bit-field cannot represent is reduced modulo 2^width; [expr.pre.incr], [expr.post.incr]
struct S { int i : 3; unsigned u : 8; unsigned long long w : 7; bool b : 1; signed char c : 4; };
int main() {
  int r = 0;
  S s{};
  s.i = 5;
  if (s.i == -3) r += 1;
  s.u = 300;
  if (s.u == 44) r += 2;
  s.i = 3;
  ++s.i;
  if (s.i == -4) r += 4;
  s.i--;
  if (s.i == 3) r += 8;
  s.u = 255;
  s.u += 1;
  if (s.u == 0) r += 16;
  s.w = 127;
  s.w++;
  if (s.w == 0) r += 32;
  s.b = 5;
  if (s.b) r += 64;
  int k = (s.i = 7);               // the result is the bit-field, after the store
  s.c = -9;
  if (k == -1 && s.c == 7) r += 128;
  return r;
}
