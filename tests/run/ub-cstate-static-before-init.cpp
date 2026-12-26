// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [basic.life]/7 and its note: before the dynamic initialization of `s`, which its constructor performs,
// the dynamic initialization of `x`, ordered before it ([basic.start.dynamic]/3), calls a member function
// for it through `use`, declared before `s` and defined after it. S is not polymorphic: the construction
// state says it (MODEL.md 9.1). Clang and GCC do not diagnose it at run time.
struct S { int v; S() : v(7) {} int get() { return v; } };
int use();
int x = use();
S s;
int use() { return s.get(); }
int main() { return x; }
