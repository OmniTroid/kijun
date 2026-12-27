// expect: ill-formed
// [basic.scope.scope]/4, /6, [namespace.unnamed]/1: the unnamed namespace extended, one scope
namespace { union { int a; }; }
namespace { int a; }
int main() { return 0; }
