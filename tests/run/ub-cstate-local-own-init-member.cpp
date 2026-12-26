// expect: undefined: a non-static member of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1: S has a non-trivial constructor; `s.a` in s's own initializer refers to a non-static
// member of s before its constructor begins execution ([basic.scope.pdecl]/1: s is declared there).
// Clang and GCC do not diagnose it at run time.
struct S { int a; S(int x) : a(x) {} };
int main() { S s(s.a); return s.a; }
