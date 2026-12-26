// expect: exit 0
// [namespace.udir]/6: declarations of a namespace after a using-directive for it are found through it
// after they appear
namespace N { int a = 1; }
using namespace N;
namespace N { int b = 2; }
int main() { return a + b == 3 ? 0 : 1; }
