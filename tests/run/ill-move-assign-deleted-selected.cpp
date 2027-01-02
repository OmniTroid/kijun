// expect: ill-formed
// [dcl.fct.def.delete]/2 (S91): a move assignment operator deleted by the program is a candidate, selected for an xvalue
struct S { int v = 1; S& operator=(const S&) = default; S& operator=(S&&) = delete; };
int main() { S a, b; a = static_cast<S&&>(b); return a.v - 1; }
