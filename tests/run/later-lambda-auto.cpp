// expect: not in the reference yet
// [expr.prim.lambda], [dcl.spec.auto]: a lambda-expression stored in a variable declared `auto`
int main() { auto f = [](int x) { return x + 1; }; return f(2); }
