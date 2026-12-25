// expect: not in the reference yet
// [expr.prim.lambda.capture]: a lambda-expression capturing `this`
struct S { int v = 2; int f() { return [this] { return v; }(); } };
int main() { S s; return s.f(); }
