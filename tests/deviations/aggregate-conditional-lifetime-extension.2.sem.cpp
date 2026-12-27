// expect: exit 0
// [class.temporary]/6, its second note: a reference bound to an aggregate temporary through a comma's right operand
// extends it, and recursively the temporary its reference member binds (S44)
int t = 0;
struct M { int v; ~M() { t = t * 10 + v; } };
struct T { const M& m; };
int main() {
  int x;
  { const T& r = (0, T{M{1}}); x = t; (void)r; }
  return x == 0 && t == 1 ? 0 : 1;
}
