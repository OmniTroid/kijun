// expect: exit 2
// [namespace.udir], [basic.lookup.unqual]/2: a member of the namespace a using-directive nominates
namespace N { int x = 2; }
using namespace N;
int main() { return x; }
