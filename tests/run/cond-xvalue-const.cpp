// expect: exit 0
// [expr.cond]/4.2, /5: xvalues of int and const int: the first converts to an rvalue reference to const int, bound
// directly, so the result is an xvalue of const int and the reference extends the evaluated operand's temporary
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
typedef const S CS;
int g = 1;
int main() { { const int& r = g ? S{1}.v : CS{2}.v; putchar('|'); if (r != 1) return 1; } putchar('\n'); return 0; }
