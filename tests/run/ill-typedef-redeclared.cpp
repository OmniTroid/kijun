// expect: ill-formed
// [basic.scope.scope]/6: a type alias redeclared as another type
typedef int T; typedef long T; int main() { return 0; }
