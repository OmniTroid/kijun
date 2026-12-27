// expect: exit 0
// [class.temporary]/6: the operands of a glvalue conditional are class member accesses of temporaries, the third
// evaluated: that temporary lives as long as the reference, of which a subobject is bound
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
struct W { S s; ~W() { putchar('w'); } };
int g = 0;
int main() {
  { const S& r = g ? W{{1}}.s : W{{2}}.s; putchar('|'); if (r.v != 2) return 1; }
  putchar('\n');
  return 0;
}
