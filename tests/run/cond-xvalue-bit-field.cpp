// expect: exit 0
// [expr.cond]/5: two bit-field xvalues give a bit-field xvalue; a reference to const binds to a temporary holding its
// value ([class.bit]/3), so the operand's temporary is destroyed at the end of the full-expression
extern "C" int putchar(int);
struct S { int v; int bf : 4; ~S() { putchar(48 + v); } };
int g = 1;
int main() { { const int& r = g ? S{1, 3}.bf : S{2, 4}.bf; putchar('|'); if (r != 3) return 1; } putchar('\n'); return 0; }
