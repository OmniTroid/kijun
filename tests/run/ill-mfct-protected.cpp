// expect: ill-formed
// [class.access.general]/1: a protected member function called from outside
struct S { protected: int f() { return 1; } }; int main() { S s; return s.f(); }
