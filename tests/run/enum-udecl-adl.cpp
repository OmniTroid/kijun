// expect: exit 0
// [basic.lookup.argdep]/3: an argument of an enumeration type named through a using-enum-declaration has the
// enumeration's namespace as its associated namespace; the using-declarators, naming no function, change nothing
namespace N { enum class E { a = 1 }; int f(E) { return 4; } }
using enum N::E;
int main() { return f(a) == 4 ? 0 : 1; }
