// expect: ill-formed
// [class.mem.general]/8: a member of an anonymous union member named as another member
struct S { int a; union { int a; float b; }; }; int main() { return 0; }
