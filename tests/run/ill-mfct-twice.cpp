// expect: ill-formed
// [class.mem.general]/8: a member function declared twice in its class
struct S { void f(); void f(); }; int main() { return 0; }
