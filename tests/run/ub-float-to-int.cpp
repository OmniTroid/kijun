// expect: undefined: the truncated value does not fit the integer type [conv.fpint]/1
int main() { double d = 1e10; int i = d; return i; }
