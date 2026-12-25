// expect: not in the reference yet
// [namespace.udir]: a using-directive
namespace N { int x = 2; }
using namespace N;
int main() { return x; }
