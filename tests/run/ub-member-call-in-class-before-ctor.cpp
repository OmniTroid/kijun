// expect: undefined
// [basic.start.dynamic]/3, [basic.life]/7: the inline static data member `y`, partially-ordered, is
// defined in the class before `S::s` is defined, so it is initialized first; `s.g()` then calls a
// member function for an object whose constructor has not begun (GCC accepts the access in the
// definition of S, Clang rejects it: catalogue member-access-in-class-definition)
struct S { int a; S() : a(5) {} int g() { return a; } static S s; static inline int y = s.g(); };
S S::s;
int main() { return S::y; }
