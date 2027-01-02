// expect: ill-formed
// [dcl.fct.def.default]/2 (S91): an explicitly defaulted move constructor has the type of the implicitly declared one,
// `S(S&&)` ([class.copy.ctor]/9); `const S&&` is none of /2's allowed differences, so the program is ill-formed
struct S { int v = 1; S() {} S(const S&) {} S(const S&&) = default; };
int main() { S a; S b = static_cast<S&&>(a); return b.v - 1; }
