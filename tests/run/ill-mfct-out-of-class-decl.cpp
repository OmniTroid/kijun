// expect: ill-formed
// [class.mem.general]/9: a member function is redeclared outside its class only by its definition
struct S { int f(); }; int S::f(); int main() { return 0; }
