// expect: ill-formed
// [class.mem.general]/8: two destructors
struct S { ~S() {} ~S(); }; int main() { return 0; }
