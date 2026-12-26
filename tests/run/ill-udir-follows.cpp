// expect: ill-formed
// [basic.lookup.unqual]/1: a using-directive is active at a point only if it precedes it: the one
// after f does not make N::x usable in f
namespace N { int x = 2; }
int f() { return x; }
using namespace N;
int main() { return f(); }
