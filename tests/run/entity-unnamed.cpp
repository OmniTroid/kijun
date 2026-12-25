// expect: exit 63
// [class.pre]/1, [class.union.anon]/1, [dcl.enum]/5, /12: unnamed classes, anonymous unions and
// unnamed enumerations, two of each in one scope, are distinct entities
struct { int a; } x = {1};
struct { char b; long c; } y = {'y', 2};
enum { u1 = 5, u2 } eu;
enum { v1 = 10 } ev;
struct H {
  union { int i; char ch; };
  union { long l; short s; };
  struct { int m; } mem;
  struct { char n[3]; } mem2;
};
int main() {
  int r = 0;
  if (x.a == 1 && y.c == 2 && sizeof(x) == sizeof(int) && sizeof(y) == 2 * sizeof(long)) r += 1;
  union { int p; char q; };
  union { long w; char z; };
  p = 3;
  w = 4;
  if (p == 3 && w == 4 && (void*)&p != (void*)&w) r += 2;
  eu = u2;
  ev = v1;
  if (eu == 6 && ev == 10) r += 4;
  H h;
  h.i = 7;
  h.l = 8;
  h.mem.m = 9;
  h.mem2.n[2] = 'k';
  if (h.i == 7 && h.l == 8 && h.mem.m == 9 && h.mem2.n[2] == 'k') r += 8;
  if (sizeof(h.mem) == sizeof(int) && sizeof(h.mem2) == 3) r += 16;
  enum { w1 = 20 } local;
  local = w1;
  if (local == 20) r += 32;
  return r;
}
