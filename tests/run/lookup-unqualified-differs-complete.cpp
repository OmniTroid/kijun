// expect: exit 4
// [class.member.lookup]/1, /6: the unqualified `x` in the member-specification of S searches the
// class scope from its point, finding nothing there, then the global `x` ([basic.lookup.unqual]/2);
// from a complete-class context it would find `S::x`. Ill-formed, no diagnostic required: the
// parser's unqualified lookups are not compared with the complete class's, and the program runs
// as Clang and GCC run it (MODEL.md 14, [I]).
int x;
struct S { static const int n = sizeof(x); char x; };
int main() { return S::n; }
