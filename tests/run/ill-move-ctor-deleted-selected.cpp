// expect: ill-formed
// [dcl.fct.def.delete]/2, [over.match.funcs.general]/9 (S91): a move constructor deleted by the program (not defaulted) is a
// candidate, selected for an xvalue, where the copy constructor is viable too
struct S { int v = 1; S() {} S(const S&) {} S(S&&) = delete; };
int main() { S a; S b = static_cast<S&&>(a); return b.v - 1; }
