// expect: exit 43
// [expr.ref]/5, [class.union.anon]/1: `s.c` and `s.x` name the members of an anonymous union member
// of S, in its definition; the union is complete at its own closing brace
struct S { union { int x; char c[3]; }; static S s; static const int n = sizeof(s.c) + sizeof(s.x) * 10; };
int main() { return S::n; }
