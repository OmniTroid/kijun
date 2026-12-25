// expect: exit 63
// [class.copy.ctor]/16, [class.copy.assign]/13: copies of unions copy the object representation,
// so the active member stays active; [class.union.general]/3: a bit-field member alone at offset 0
union U { int i; float f; };
struct S { U u; int n; };
union B { int x : 3; unsigned y : 5; char c; };
U pass(U v) { v.i = v.i + 1; return v; }
int main() {
  int r = 0;
  S a = {{1}, 2};
  a.u.f = 2.0f;
  S b = {{0}, 0};
  b = a;                         // the trivial copy assignment of S, and so of U
  if (b.u.f == 2.0f && b.n == 2) r += 1;
  U u = {4};
  U v = pass(u);
  if (v.i == 5 && u.i == 4) r += 2;
  B bb = {3};
  if (bb.x == 3) r += 4;
  bb.y = 31;
  if (bb.y == 31) r += 8;
  bb.x = 5;                      // reduced to the width of x
  if (bb.x == -3) r += 16;
  if (sizeof(B) == sizeof(int) && sizeof(S) == 2 * sizeof(int)) r += 32;
  return r;
}
