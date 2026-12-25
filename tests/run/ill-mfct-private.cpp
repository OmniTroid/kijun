// expect: ill-formed
// [class.access.general]/1: a private member function called from outside
class S { int f() { return 1; } }; int main() { S s; return s.f(); }
