// expect: exit 255
// [class.mem.general]/7, /24, [basic.align], [expr.sizeof]/2, [expr.alignof]: layout on the
// target (Itanium C++ ABI), observed through sizeof, alignof and pointer comparison
struct CI { char c; int i; };
struct IC { int i; char c; };
struct D { char c; double d; short s; };
struct Empty {};
struct HasEmpty { Empty e; char c; };
struct Arr { char c[2]; short s; };
struct R { int& r; char c; };
struct Nest { char c; CI ci; };
int main() {
  int r = 0;
  if (sizeof(CI) == 8 && alignof(CI) == 4 && sizeof(IC) == 8 && sizeof(D) == 24 && alignof(D) == 8) r += 1;
  if (sizeof(Empty) == 1 && sizeof(HasEmpty) == 2 && sizeof(Arr) == 4 && alignof(Arr) == 2) r += 2;
  if (sizeof(R) == 16 && alignof(R) == 8 && sizeof(Nest) == 12 && sizeof(Nest) * 2 == 24) r += 4;
  CI s;
  // [expr.eq]/4: past the end of c is not the address of i: there is padding
  if ((void*)(&s.c + 1) != (void*)&s.i) r += 8;
  Arr a;
  // ... but past the end of c is the address of s here
  if ((void*)(a.c + 2) == (void*)&a.s && (void*)&a == (void*)a.c) r += 16;
  // [expr.rel]/4: later members compare greater
  if ((void*)&s.c < (void*)&s.i && a.c < a.c + 2) r += 32;
  int m[2][2];
  // the end of the first row is the address of the second
  if (&m[0][0] + 2 == &m[1][0] && &m[0][1] < &m[1][0]) r += 64;
  Nest n;
  if ((void*)&n.ci.i > (void*)&n.c && sizeof(n.ci) == 8) r += 128;
  return r;
}
