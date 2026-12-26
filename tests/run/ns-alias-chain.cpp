// expect: exit 0
// [namespace.alias]/4: an alias of an alias denotes the namespace; an alias in a using-directive
// ([namespace.udir]/1) nominates it
namespace N { int x = 3; }
namespace M = N;
namespace K = M;
using namespace K;
int main() { return x + K::x == 6 ? 0 : 1; }
