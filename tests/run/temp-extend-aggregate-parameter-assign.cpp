// expect: exit 0
// [class.temporary]/6, [over.assign]/1, [expr.call]/7: a user-declared assignment operator taking a class with a
// reference member by value
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct A { int x = 0; A& operator=(T0 t) { putchar('a'); x = t.m.v; return *this; } };
int main() {
  A a;
  a = T0{M{6}};
  putchar('b');
  putchar('\n');
  return a.x - 6;
}
