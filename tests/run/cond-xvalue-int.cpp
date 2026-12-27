// expect: exit 61
// [expr.cond]/5: two xvalues of type int give an xvalue, so the reference binds the member of the evaluated operand's
// temporary, which lives as long as the reference ([class.temporary]/6); before S43 the result was a prvalue, the
// reference bound a new temporary and S{1} was destroyed at the end of the full-expression (exit 16), a bug of S5
int t = 0;
struct S { int v; ~S() { t = t * 10 + v; } };
int g = 1;
int main() { { const int& r = g ? S{1}.v : S{2}.v; t = t * 10 + 5 + r; } return t; }
