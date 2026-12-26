// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [dcl.init.aggr]/8: the aggregate t's elements are initialized in order; its member s, initialized by
// S's constructor, has not begun its construction while u's initializer runs, so `t.s.f()` there is
// undefined ([basic.life]/7; MODEL.md 9.1). t itself, which no constructor initializes, may be used in
// its own initializer (S19 [I]: `t.u` before s would be an erroneous read only). Clang and GCC do not
// diagnose it at run time.
struct S { int v; S(int x) : v(x) {} int f() { return v; } };
struct T { int u; S s; };
int main() { T t = {t.s.f(), S(2)}; return t.u; }
