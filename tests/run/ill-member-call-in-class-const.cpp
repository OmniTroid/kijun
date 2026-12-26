// expect: ill-formed
// [over.match.funcs.general]/4, /5, [expr.ref]/5: `s.f()` for the const object `s`, in the definition
// of S, of a member function that is not const: the implicit object parameter `S&` does not bind
struct S { int f() { return 1; } static const S s; static const int n = sizeof(s.f()); };
const S S::s{};
int main() { return S::n; }
