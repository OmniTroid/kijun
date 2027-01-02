// expect: exit 0
// [class.copy.ctor]/2 (S91, lifted from S90's stop): a move constructor taking `const X&&`
struct S { int v = 1; S() {} S(const S&&) {} }; int main() { S a; return a.v - 1; }
