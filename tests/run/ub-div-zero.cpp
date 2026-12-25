// expect: undefined: division by zero [expr.mul]/4
int zero() { return 0; }
int main() { return 1 / zero(); }
