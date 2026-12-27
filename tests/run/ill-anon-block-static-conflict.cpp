// expect: ill-formed
// [basic.scope.block]/2, [basic.scope.scope]/6: a member of a static anonymous union and a variable of
// its name in one block
int main() { int a = 0; static union { int a; }; return a; }
