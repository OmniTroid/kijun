// expect: ill-formed
// [expr.const.core]/2 (S67): neither is operator new[] ([new.delete.array])
constexpr int f() { void* p = operator new[](4); operator delete[](p); return 1; }
static_assert(f() == 1);
int main() { return 0; }
