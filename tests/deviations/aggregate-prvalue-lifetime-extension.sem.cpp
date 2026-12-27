// expect: exit 0
// [class.temporary]/6, [dcl.init.general]/16.6.1: `T t = T{M{1}};` initializes t by the prvalue, so the M its reference
// member binds persists for t's lifetime, after the end of the declaration (S44)
int t = 0;
struct M { int v; ~M() { t = t * 10 + v; } };
struct T { const M& m; };
int main() {
  int x;
  { T a = T{M{1}}; x = t; }
  return x == 0 && t == 1 ? 0 : 1;
}
