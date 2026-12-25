// expect: ill-formed
// [basic.scope.scope]/4, /6: a typedef-name for another type corresponds to a class of the same
// name in the same scope and denotes another entity
struct S {}; typedef int S;
int main() { return 0; }
