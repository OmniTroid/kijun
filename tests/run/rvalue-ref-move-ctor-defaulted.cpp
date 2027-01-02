// expect: exit 0
// [class.copy.ctor]/2, /12, [dcl.fct.def.default] (S91, lifted from S90's stop): a defaulted move constructor, trivial
struct S { int v = 1; S() {} S(S&&) = default; }; int main() { S a; S b = static_cast<S&&>(a); return b.v - 1; }
