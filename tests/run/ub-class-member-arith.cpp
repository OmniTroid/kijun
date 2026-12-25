// expect: undefined: pointer arithmetic outside the object [expr.add]/4
// [expr.add]/4: a member that is not an array element is an array of one
struct S { int a, b, c; }; int main() { S s{1, 2, 3}; int* p = &s.a + 2; return 0; }
