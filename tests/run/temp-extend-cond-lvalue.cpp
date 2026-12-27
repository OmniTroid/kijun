// expect: exit 0
// [class.temporary]/6: a glvalue conditional of two lvalues of which one is a temporary expression (a static_cast
// binding a subobject of a temporary); when it is evaluated its temporary is extended, otherwise the variable is
// bound
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int g = 1;
int x = 7;
int main() {
  { const int& r = g ? static_cast<const int&>(S{1}.v) : x; putchar('|'); if (r != 1) return 1; }
  { const int& r = !g ? static_cast<const int&>(S{2}.v) : x; putchar('|'); if (r != 7) return 2; }
  putchar('\n');
  return 0;
}
