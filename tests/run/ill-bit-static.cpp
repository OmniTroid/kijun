// expect: ill-formed
// [class.bit]/1: a bit-field is not a static member
struct S { static int a : 3; }; int main() { return 0; }
