// expect: ill-formed
// [class.copy.assign]/2, /4 (S91): a user-declared move constructor suppresses the implicit move assignment operator and
// defines the implicit copy assignment operator as deleted, so no assignment operator can assign the xvalue
struct S { int v = 1; S() {} S(S&&) {} };
int main() { S a, b; a = static_cast<S&&>(b); return a.v - 1; }
