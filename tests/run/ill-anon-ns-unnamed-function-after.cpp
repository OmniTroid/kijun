// expect: ill-formed
// [basic.scope.scope]/4, /6: a member of an anonymous union of a namespace and a function of its name
namespace { union { int a; }; int a() { return 0; } }
int main() { return 0; }
