// expect: exit 15
// [intro.memory]/3 and its note, [intro.execution]/10: bit-fields separated by a zero-width
// bit-field, by another member or by a class boundary are separate memory locations, so
// unsequenced stores to them are defined; [dcl.init.general]/16 (MODEL.md section 14)
struct In { int a : 3; };
struct S {
  int a : 3;
  int : 0;
  int b : 3;
  char c;
  int d : 3;
  In in;
  int e : 3 = 9;              // reduced to the width, as a store is
};
int main() {
  int r = 0;
  S s{};
  int x = (s.a = 1) + (s.b = 2);
  if (x == 3 && s.a == 1 && s.b == 2) r += 1;
  int y = (s.b = 3) + (s.d = 1);
  if (y == 4) r += 2;
  int z = (s.d = 2) + (s.in.a = 3);
  if (z == 5 && s.in.a == 3) r += 4;
  S t;
  if (t.e == 1) r += 8;
  return r;
}
