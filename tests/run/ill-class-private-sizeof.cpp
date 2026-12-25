// expect: ill-formed
// [class.access.general]/4: access is checked in an unevaluated operand too
struct S { private: int x; }; int main() { S s{}; return sizeof(s.x); }
