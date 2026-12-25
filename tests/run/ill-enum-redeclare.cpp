// expect: ill-formed
// [basic.scope.scope]: an enumerator and a variable in one scope
int main() { int a = 0; enum E { a }; return a; }
