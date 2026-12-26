// expect: exit 2
// [namespace.udir]/3, [basic.lookup.unqual]/2: a using-directive at namespace scope makes N's members
// usable after it: x is found through it
namespace N { int x = 2; }
using namespace N;
int main() { return x; }
