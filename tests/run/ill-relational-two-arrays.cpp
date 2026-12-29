// expect: ill-formed
// [expr.rel]/1, /2: as for equality, two operands of array type are not converted, and arrays are not of arithmetic,
// enumeration or pointer type
int a[2], b[2];
int main() { return a < b; }
