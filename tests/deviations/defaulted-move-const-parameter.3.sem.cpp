// expect: ill-formed
// [dcl.fct.def.default]/2 (S91): an explicitly defaulted move assignment operator has the type of the implicitly declared
// one, `S& (S&&)` ([class.copy.assign]/5); `const S&&` is none of /2's allowed differences
struct S { int v = 1; S& operator=(const S&) = default; S& operator=(const S&&) = default; };
int main() { S a, b; a = static_cast<S&&>(b); return a.v - 1; }
