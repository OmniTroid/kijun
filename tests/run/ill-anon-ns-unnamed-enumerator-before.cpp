// expect: ill-formed
// [basic.scope.scope]/4, /6: an enumerator and a member of an anonymous union of its name
namespace { enum { a }; union { int a; }; }
int main() { return 0; }
