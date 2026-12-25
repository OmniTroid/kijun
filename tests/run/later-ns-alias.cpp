// expect: not in the reference yet
// [namespace.alias]: a namespace alias
namespace N { int x = 2; }
namespace M = N;
int main() { return M::x; }
