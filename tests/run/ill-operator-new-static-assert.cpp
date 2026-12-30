// expect: ill-formed
// [expr.const.core]/2, [dcl.pre]/13 (S67): operator new is not constexpr ([new.delete.single]), so an invocation of it is not
// a constant expression
constexpr int f() { void* p = operator new(4); operator delete(p); return 1; }
static_assert(f() == 1);
int main() { return 0; }
