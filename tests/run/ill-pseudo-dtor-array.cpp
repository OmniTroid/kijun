// expect: ill-formed
// [expr.ref]/4, /5 (S61): an object expression of array type has neither a pseudo-destructor nor a destructor
using A = int[2];
int main() { int a[2] = {1, 2}; a.~A(); return 0; }
