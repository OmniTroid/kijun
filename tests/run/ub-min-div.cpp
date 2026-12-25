// expect: undefined: signed integer overflow [expr.mul]/4
int main() { int m = -2147483647 - 1; int d = -1; return m % d; }
