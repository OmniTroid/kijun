// expect: undefined: the truncated value does not fit the integer type [conv.fpint]/1
// [expr.assign]/6: E1 = E1 op E2, converted back to the type of E1
int main() { int i = 2000000000; i += 1e9; return i; }
