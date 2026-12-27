// expect: ill-formed
// [dcl.spec.general]/2: at most one constexpr, in a member-declaration
struct S { static constexpr constexpr int n = 1; };
int main() { return S::n; }
