// expect: exit 5
// [namespace.unnamed]/1: a member of an unnamed namespace, found through the implicit using-directive
namespace { int x = 5; }
int main() { return x; }
