// expect: not in the reference yet
// [expr.prim.lambda.capture]: a lambda-expression with a capture-default, as an argument
int apply(int x) { return x; }
int main() { int y = 2; return apply([&] { return y; }()); }
