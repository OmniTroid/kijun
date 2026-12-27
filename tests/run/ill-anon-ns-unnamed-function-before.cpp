// expect: ill-formed
// [basic.scope.scope]/4, /6: a function and a member of an anonymous union of its name declared after it
namespace { int a(); union { int a; }; }
int main() { return 0; }
