// expect: exit 0
// [basic.lookup.unqual]/2: a declaration in an inner scope hides a name found through a
// using-directive: N's x appears in the global namespace, the block's x is found first
namespace N { int x = 2; }
using namespace N;
int f() { int x = 7; return x; }
int main() { return f() == 7 && x == 2 ? 0 : 1; }
