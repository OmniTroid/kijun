// expect: exit 0
// [dcl.ref]/6, [expr.const.core]/2: within a constant evaluation, a reference result designating a local of a function
// whose call has ended may be bound and passed on, and its address compared with itself ([basic.compound]/6,
// implementation-defined: compared as a pointer to its object, MODEL.md 9.2 [I]); nothing reads it, so each condition is a
// core constant expression (before S54 every binding of such a reference was an undefined indirection, a bug)
constexpr const int& f() { int x = 1; const int& q = x; return q; }
constexpr const int& id(const int& y) { return y; }
constexpr bool g() { const int& r = f(); return true; }
constexpr bool h() { const int& r = id(f()); return &r == &r; }
static_assert(g());
static_assert(h());
static_assert(&f() != nullptr);
const int& d = f();   // [basic.start.static]/2: not constant-initialized (/2, /3), dynamically; defined
int main() { return 0; }
