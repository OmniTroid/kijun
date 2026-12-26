// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [basic.life]/7, its note: before the dynamic initialization of an object with static storage
// duration. `n`'s dynamic initializer calls get(), declared before the array `a` and defined after it,
// which calls a member function of a[1]: each element is unconstructed until its constructor begins
// ([basic.start.dynamic]/3: n is initialized before a, in the order of the definitions; MODEL.md 9.1).
// Clang and GCC do not diagnose it at run time.
struct S { int v; S() : v(3) {} int f() { return v; } };
int get();
int n = get();
S a[2];
int get() { return a[1].f(); }
int main() { return n; }
