// expect: not in the reference yet
// [expr.prim.lambda]: a lambda-expression called at once
int main() { return [] { return 4; }(); }
