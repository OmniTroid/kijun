// expect: exit 4
// [over.match.funcs.general]/4: `s.f()` for the const object `s` in the definition of S, in an
// unevaluated operand, selects the const member function
struct S { int f() const { return 1; } static const S s; static const int n = sizeof(s.f()); };
const S S::s{};
int main() { return S::n; }
