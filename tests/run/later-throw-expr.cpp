// expect: not in the reference yet
// [expr.throw], [expr.cond]/2: a throw-expression as an operand of `?:`
int f(int x) { return x > 0 ? x : throw 1; }
int main() { return f(2); }
