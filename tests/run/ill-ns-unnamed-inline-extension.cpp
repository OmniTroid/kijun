// expect: ill-formed
// [namespace.unnamed]/1, [namespace.def.general]/4: the second definition is `inline namespace unique`,
// extending the unnamed namespace, which its first definition did not declare inline
namespace { int a = 1; }
inline namespace { int b = 2; }
int main() { return a + b; }
