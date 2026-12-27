// expect: exit 0
// [class.temporary]/4, /6: a reference member of an aggregate temporary that no reference extends: the temporary it
// binds persists for the lifetime of the reference member, the aggregate temporary's, to the end of the
// full-expression, destroyed after it (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T { const M& m; ~T() { putchar('t'); } };
int main() {
  int k = T{M{1}}.m.v;
  putchar('|');
  int j = (T{M{2}}, 3);
  putchar('|');
  putchar('\n');
  return k + j - 4;
}
