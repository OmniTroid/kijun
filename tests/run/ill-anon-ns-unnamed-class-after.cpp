// expect: ill-formed
// [basic.scope.scope]/4, /6: a member of an anonymous union and a class of its name declared after it
namespace { union { int a; }; struct a {}; }
int main() { return 0; }
