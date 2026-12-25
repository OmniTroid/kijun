// expect: not in the reference yet
// [basic.lookup.qual.general]/3: `S::a`, a member of an anonymous union member, named in the
// member-specification of S before S is complete, in an unevaluated operand
struct S { union { int a; char b; }; static const int n = sizeof(S::a); };
int main() { return S::n; }
