// expect: exit 0
// [class.temporary]/6, /11, [expr.call]/7: as probe 1, for a parameter whose class has a destructor (S45)
int t = 0;
struct M { int v; ~M() { t = t * 10 + v; } };
struct X { int v; ~X() { t = t * 10 + 8; } };
struct T3 { const M& m; int k; ~T3() { t = t * 10 + 9; } };
int f(T3) { return 0; }
int main() {
  f(T3{M{1}, X{2}.v});
  return t == 918 ? 0 : 1;
}
