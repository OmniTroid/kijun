// expect: ill-formed
// [basic.lookup.qual.general]/3, [class.member.lookup]/3: from a point in the member-specification
// that is not in a complete-class context, the search in the class finds only the members declared
// before that point; `S::n` is declared after it
struct S { static const int m = S::n; static const int n = 3; };
int main() { return S::m; }
