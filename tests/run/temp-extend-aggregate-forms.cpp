// expect: exit 0
// [class.temporary]/6: the forms of the list within a reference member's initializer: a member of a temporary, the
// right operand of a comma, a glvalue conditional (only the evaluated operand's temporary exists), a static_cast (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct S { M v; };
int g = 1;
int main() {
  {
    T0 a{S{{1}}.v};
    T0 b{(M{3}, M{2})};
    T0 c{g ? M{4} : M{5}};
    T0 d{static_cast<const M&>(M{6})};
    putchar('|');
    if (a.m.v != 1 || b.m.v != 2 || c.m.v != 4 || d.m.v != 6) return 1;
  }
  putchar('\n');
  return 0;
}
