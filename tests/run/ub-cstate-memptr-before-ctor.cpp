// expect: undefined: a non-static member of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, [expr.mptr.oper]/2: `s.*pm` in s's own initializer designates a non-static member of
// s before its constructor begins (MODEL.md 14 [I]: `E1.*E2` refers to the member it selects, as
// `E1.m` does). Clang and GCC do not diagnose it at run time.
struct S { int a; S(int x) : a(x) {} };
int S::* pm = &S::a;
int main() { S s(s.*pm); return s.a; }
