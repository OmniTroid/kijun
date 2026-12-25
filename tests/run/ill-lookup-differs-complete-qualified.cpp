// expect: ill-formed (no diagnostic required)
// [class.member.lookup]/6: `S::x` in the member-specification of S is a search from its point, which
// finds `B::x` (/3, /4); the search from a complete-class context of S finds `S::x`, declared later,
// so the program is ill-formed, no diagnostic required. Clang and GCC accept it (exit 4); the
// reference diagnoses it, the log holding the whole class (MODEL.md 14, [I]).
struct B { int x; };
struct S : B { static const int n = sizeof(S::x); char x; };
int main() { return S::n; }
