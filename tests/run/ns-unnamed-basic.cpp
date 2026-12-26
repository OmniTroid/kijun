// expect: exit 0
// [namespace.unnamed]/1: a member of an unnamed namespace is used unqualified, through the implicit
// using-directive, and as ::x, by qualified lookup in the global namespace, which searches the
// unnamed namespace it nominates ([namespace.qual]/1)
namespace { int x = 5; }
int main() { return x == 5 && ::x == 5 ? 0 : 1; }
