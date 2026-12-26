// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [basic.scope.pdecl]/1: s is declared before its initializer; [basic.life]/7, its note: before the
// dynamic initialization of an object with static storage duration, its storage is allocated but its
// lifetime has not begun, and its constructor has not begun when `s.f()` runs (MODEL.md 9.1). Clang
// and GCC do not diagnose it at run time.
struct S { int v; S(int x) : v(x) {} int f() { return v; } };
int get() { static S s(s.f() + 1); return s.v; }
int main() { return get(); }
