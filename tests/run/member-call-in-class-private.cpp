// expect: exit 7
// [class.access.general]/2, [expr.ref]/5: a private static member function called in the definition
// of its own class, by `S::f()` in an inline static data member's initializer
class S { static int f() { return 7; } public: static inline int x = S::f(); };
int main() { return S::x; }
