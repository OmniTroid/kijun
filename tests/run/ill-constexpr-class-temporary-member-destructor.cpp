// expect: ill-formed
// [expr.const.core]/2, [class.dtor]/9, /13: the temporary's defaulted destructor is constexpr, but destroys a member
// whose destructor is user-provided
struct M { ~M() {} };
struct T { int v; M m; };
static_assert(T{5}.v == 5);
int main() { return 0; }
