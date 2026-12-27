// expect: exit 0
// [class.temporary]/6: a glvalue conditional expression whose operand is a temporary expression: of the two
// temporaries only the evaluated operand's exists, and the reference extends it ([expr.cond]/5: two xvalues of type
// int give an xvalue, two of a class type too)
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int g = 1;
int main() {
  { const int& r = g ? S{1}.v : S{2}.v; putchar('|'); if (r != 1) return 1; }
  { const int& r = !g ? S{3}.v : S{4}.v; putchar('|'); if (r != 4) return 2; }
  { const S& r = g ? S{5} : S{6}; putchar('|'); if (r.v != 5) return 3; }
  putchar('\n');
  return 0;
}
