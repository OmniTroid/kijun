// expect: ill-formed
// [basic.scope.scope]/6: a type alias redeclared in its scope denotes the same type, its const included
typedef const int CI;
typedef int CI;
int main() { return 0; }
