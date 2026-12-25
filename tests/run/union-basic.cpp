// expect: exit 255
// [class.union.general]/2, /3, /6, [dcl.init.aggr]/6, /21, [class.copy.ctor]/16: the active member
// of a union, set by initialization and by assignment, kept by a copy
union U { int i; float f; char c[4]; };
union V { int a; long long b = 7; };
struct In { int x; int y; };
union W { In s; int k; };
struct Outer { U u; int n; };
int main() {
  int r = 0;
  U u = {5};                     // the first member
  if (u.i == 5) r += 1;
  u.f = 1.5f;                    // begins the lifetime of u.f, ends that of u.i
  if (u.f == 1.5f) r += 2;
  U d = {.c = {'a', 'b'}};
  if (d.c[0] == 'a' && d.c[1] == 'b' && d.c[3] == 0) r += 4;
  V v;                           // default-initialized: b from its default member initializer
  if (v.b == 7) r += 8;
  v.a = 3;
  if (v.a == 3) r += 16;
  U e = u;                       // copies the object representation: f stays active
  if (e.f == 1.5f) r += 32;
  W w = {{1, 2}};
  w.k = 4;
  w.s.x = 9;                     // S(w.s.x) contains w.s: a new In, then its x assigned
  if (w.s.x == 9) r += 64;
  Outer o = {7, 8};              // braces elided: the union's first member, then n
  if (o.u.i == 7 && o.n == 8) r += 128;
  return r;
}
