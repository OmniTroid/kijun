// expect: ill-formed
// [basic.scope.scope]/4, /6: a member of an anonymous union of a namespace and a variable of its name
// declared after it correspond and denote different entities
namespace { union { int a; }; int a; }
int main() { return 0; }
