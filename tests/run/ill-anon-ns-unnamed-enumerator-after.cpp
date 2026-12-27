// expect: ill-formed
// [basic.scope.scope]/4, /6: a member of an anonymous union and an enumerator of its name
namespace { union { int a; }; enum { a }; }
int main() { return 0; }
