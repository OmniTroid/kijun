// expect: undefined: division by zero [expr.mul]/4
// [expr.mul]/4: a negative zero is a zero ([conv.bool])
int main() { double z = -0.0; double inf = 1e308 * 10; return inf / z < 0; }
