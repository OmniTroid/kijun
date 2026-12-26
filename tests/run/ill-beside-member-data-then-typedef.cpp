// expect: ill-formed
// [basic.scope.scope]/4, /6: a data member and a later member typedef-name of its name conflict
struct S { int x; typedef int x; };
int main() { return 0; }
