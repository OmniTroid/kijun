// expect: ill-formed
// [basic.scope.scope]/4, /6: a variable and a later typedef-name of its name conflict
int x;
typedef int x;
int main() { return 0; }
