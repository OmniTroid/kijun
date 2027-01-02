// expect: not in the reference yet
// [class.copy.ctor]/2, [dcl.fct.def.default] (S90): a defaulted move constructor
struct S { int v = 1; S() {} S(S&&) = default; }; int main() { S a; S b = static_cast<S&&>(a); return b.v - 1; }
