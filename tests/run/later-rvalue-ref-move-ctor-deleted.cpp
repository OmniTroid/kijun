// expect: not in the reference yet
// [class.copy.ctor]/2, [dcl.fct.def.delete] (S90): a deleted move constructor
struct S { int v = 1; S() {} S(const S&) {} S(S&&) = delete; }; int main() { S a; S b = a; return b.v - 1; }
