// expect: undefined: a non-static member of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, [dcl.init.aggr]/8: a[0]'s initializer reads a[1].v, a member of an element whose
// constructor has not begun. Clang and GCC do not diagnose it at run time.
struct S { int v; S(int x) : v(x) {} };
int main() { S a[2] = {S(a[1].v), S(2)}; return a[1].v; }
