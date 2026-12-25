// expect: undefined: pointer arithmetic outside the array [expr.add]/4
int main() { int a[3]; int* p = a + 4; return 0; }
