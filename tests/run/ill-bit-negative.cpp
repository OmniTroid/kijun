// expect: ill-formed
// [class.bit]/1: the width is not negative
struct S { int a : -1; }; int main() { return 0; }
