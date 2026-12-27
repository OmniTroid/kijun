// expect: ill-formed
// [dcl.spec.general]/2: at most one inline, in a member-declaration
struct S { static inline inline int n = 5; };
int main() { return S::n; }
