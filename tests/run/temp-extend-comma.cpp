// expect: exit 0
// [class.temporary]/6: a comma expression that is a glvalue whose right operand is a temporary expression
// ([expr.comma]/1: of its value category); the left operand is evaluated first and its temporary destroyed at the
// end of the full-expression
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int main() {
  {
    const int& r = (S{1}, S{2}.v);
    putchar('|');
    if (r != 2) return 1;
  }
  {
    const int& q = (0, S{3}.v);
    putchar('|');
    if (q != 3) return 2;
  }
  putchar('\n');
  return 0;
}
