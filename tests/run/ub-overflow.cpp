// expect: undefined: signed integer overflow [expr.pre]/4
int main() { int x = 2147483647; return x + 1; }
