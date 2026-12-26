// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [dcl.init.aggr]/2, /8: the elements of `a` are initialized in increasing subscript order, each
// initialization sequenced before the next; [basic.life]/7: `a[1].f()` in the initializer of a[0]'s
// successor calls a member function of a[1] before its constructor begins. Clang and GCC do not
// diagnose it at run time.
struct S { int v; S(int x) : v(x) {} int f() { return v; } };
int main() { S a[2] = {S(1), S(a[1].f())}; return a[0].v; }
