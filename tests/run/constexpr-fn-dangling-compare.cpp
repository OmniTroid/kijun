// expect: exit 1
// [basic.compound]/6: a pointer to a local of a function whose call has ended is not valid in the context of a later
// evaluation, and its equality comparison is implementation-defined (MODEL.md 9.2 [I]: compared as a pointer to its
// object, as at run time; Clang and GCC agree); not an operation with undefined behavior, so a core constant expression
// ([expr.const.core]/2). At run time GCC returns the null pointer value from `leak`, so `main` does not compare it
constexpr int* leak() { int x = 1; return &x; }
static_assert(leak() != nullptr);
int main() { return 1; }
