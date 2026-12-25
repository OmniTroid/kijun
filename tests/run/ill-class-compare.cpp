// expect: ill-formed
// [class.pre]/8 (note): class objects have no equality operator here
struct S { int a; }; int main() { S a{}, b{}; return a == b; }
