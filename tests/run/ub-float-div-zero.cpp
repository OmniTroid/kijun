// expect: undefined: division by zero [expr.mul]/4
// [expr.mul]/4 for floating operands too, though the type has infinities ([expr.pre]/4, note)
int main() { double z = 0; double r = 1.0 / z; return r > 0; }
