// expect: ill-formed
// [class.bit]/1: a bit-field has integral or enumeration type
struct S { double d : 3; }; int main() { return 0; }
