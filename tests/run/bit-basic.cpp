// expect: exit 255
// [class.bit]/1, /3, /4, [expr.assign]/1, /7, [dcl.init.ref]/5: bit-fields keep the values that fit
// their width; a reference to const binds to a temporary holding the value
struct S {
  int a : 3;
  unsigned b : 5;
  long long c : 40;
  int d : 10;
  char e;
};
struct T { unsigned x : 4 = 9; unsigned y : 4 {3}; int z; };
int read(const int& r) { return r; }
int main() {
  int r = 0;
  S s = {3, 31, -5, 100, 'e'};
  if (s.a == 3 && s.b == 31 && s.c == -5 && s.d == 100 && s.e == 'e') r += 1;
  s.a = -4;
  s.b = 0;
  s.c = (1ll << 39) - 1;
  if (s.a == -4 && s.b == 0 && s.c == (1ll << 39) - 1) r += 2;
  T t;
  t.z = 1;
  if (t.x == 9 && t.y == 3) r += 4;
  T u = t;                         // the implicit copy copies the bit-fields
  t.x = 1;
  if (u.x == 9 && u.y == 3 && t.x == 1) r += 8;
  const int& cr = s.a;             // bound to a temporary, not to the bit-field
  s.a = 2;
  if (cr == -4 && read(s.a) == 2) r += 16;
  S z{.b = 7, .e = 'z'};
  if (z.a == 0 && z.b == 7 && z.c == 0 && z.d == 0 && z.e == 'z') r += 32;
  (s.a = 1) + (s.e = 2);           // a bit-field and another member are separate memory locations
  if (s.a == 1 && s.e == 2) r += 64;
  if (sizeof(T) == 2 * sizeof(int)) r += 128;
  return r;
}
