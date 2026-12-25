// expect: undefined: the truncated value does not fit the integer type [conv.fpint]/1
// [conv.fpint]/1: no reduction modulo 2^N, unlike [conv.integral]
int main() { double d = -1.0; unsigned u = d; return u > 0; }
