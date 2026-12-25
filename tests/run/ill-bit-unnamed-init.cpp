// expect: ill-formed
// [class.bit]/2: an unnamed bit-field cannot be initialized
struct S { int : 3 = 1; int x; }; int main() { return 0; }
