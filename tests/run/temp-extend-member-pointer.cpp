// expect: exit 0
// [class.temporary]/6: `.*` whose left operand is a temporary expression and whose right operand is a pointer to
// data member of non-reference type; [expr.mptr.oper]/6: an xvalue
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int S::* pm = &S::v;
int main() {
  {
    const int& r = S{1}.*pm;
    putchar('|');
    if (r != 1) return 1;
  }
  putchar('\n');
  return 0;
}
