// expect: undefined: subtraction of pointers into different arrays [expr.add]/5
int main() { int a[2]; int b[2]; return a + 1 - (b + 1); }
