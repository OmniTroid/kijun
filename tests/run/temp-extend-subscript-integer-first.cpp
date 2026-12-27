// expect: exit 0
// [class.temporary]/6, [expr.sub]/1: subscripting of an array operand written second, `1[S{...}.a]`, also extends the
// temporary; before S43 it stopped
extern "C" int putchar(int);
struct S { int a[2]; ~S() { putchar('s'); } };
int main() { { const int& r = 1[S{{4, 5}}.a]; putchar('|'); if (r != 5) return 1; } putchar('\n'); return 0; }
