// expect: exit 5
// [class.bit]/1, [expr.const.core]/2: a bit-field's width from a member of a class temporary (S48; before S48 called
// ill-formed)
struct S { int v; int w; };
struct Q { unsigned b : S{0, 3}.w; unsigned c : (S{1}, S{4}).v; };
int main() { Q q{}; q.b = 9; q.c = 4; return q.b + q.c; }
