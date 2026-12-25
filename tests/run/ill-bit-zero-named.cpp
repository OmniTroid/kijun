// expect: ill-formed
// [class.bit]/2: only an unnamed bit-field may have width zero
struct S { int a : 0; }; int main() { return 0; }
