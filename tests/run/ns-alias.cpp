// expect: exit 2
// [namespace.alias]/1, /4: a namespace alias at namespace scope names its namespace in a
// nested-name-specifier
namespace N { int x = 2; }
namespace M = N;
int main() { return M::x; }
