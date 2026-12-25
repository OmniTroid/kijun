// expect: ill-formed
// [class.bit]/1: the width is an integral constant expression
int n = 3; struct S { int a : n; }; int main() { return 0; }
