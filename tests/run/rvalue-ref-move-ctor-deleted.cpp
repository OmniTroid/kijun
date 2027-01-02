// expect: exit 0
// [class.copy.ctor]/2, [dcl.fct.def.delete] (S91, lifted from S90's stop): a deleted move constructor; the lvalue is copied
struct S { int v = 1; S() {} S(const S&) {} S(S&&) = delete; }; int main() { S a; S b = a; return b.v - 1; }
