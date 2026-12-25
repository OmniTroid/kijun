// expect: ill-formed
// [class.access.general]/1: a private constructor
class S { S() {} }; int main() { S a; return 0; }
