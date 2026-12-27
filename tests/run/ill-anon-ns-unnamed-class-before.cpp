// expect: ill-formed
// [basic.scope.scope]/4, /6: a class and a member of an anonymous union of its name correspond ("other
// than of an anonymous union")
namespace { struct a {}; union { int a; }; }
int main() { return 0; }
