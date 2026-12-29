// expect: ill-formed
// [basic.compound]/6, [expr.unary.op]/1, [expr.const.core]/2: an indirection through a pointer value that is not valid in
// the context of the evaluation (it points to a local of a function whose call has ended) has undefined behavior, so the
// condition is not a core constant expression even though nothing reads the lvalue. Clang and GCC accept it (catalogue
// entry constexpr-indirection-dangling-pointer).
constexpr const int* f() { int x = 1; return &x; }
constexpr bool g() { const int& r = *f(); return true; }
static_assert(g());
int main() { return 0; }
