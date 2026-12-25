// expect: ill-formed
// [basic.scope.scope]/6: a variable and a type alias of one name in one scope
typedef int T; int T; int main() { return 0; }
