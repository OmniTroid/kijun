// expect: ill-formed
// [class.access.general]/1: a protected member named outside the class
struct S { protected: int x; }; int main() { S s{}; return s.x; }
