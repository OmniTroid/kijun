// expect: exit 11
// [stmt.dcl]/3, [basic.start.static]/2, [expr.const.core]/2: block variables with static storage duration constant-
// initialized from members of class temporaries
struct S { int v; int w; };
int f() { static int x = S{5, 6}.w; return x; }
int g() { static const int y = S{5}.v; return y; }
int main() { return f() + g(); }
