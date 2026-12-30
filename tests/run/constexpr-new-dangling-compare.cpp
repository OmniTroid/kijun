// expect: exit 0
// [basic.compound]/6, [expr.const.core]/2 (S63): a comparison of a pointer whose storage a delete-expression deallocated is
// implementation-defined, not undefined, so it may be part of a core constant expression (MODEL.md 9.1's S53 [I])
constexpr bool f() { int* p = new int(1); delete p; return p != nullptr; }
static_assert(f());
int main() { return 0; }
