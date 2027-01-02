// expect: not in the reference yet
// [class.copy.ctor]/2 (S90): a move constructor taking `const X&&`
struct S { int v = 1; S() {} S(const S&&) {} }; int main() { S a; return a.v - 1; }
