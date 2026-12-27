// expect: ill-formed
// [basic.scope.scope]/6: a variable named as a typedef name for linkage purposes in its scope
typedef struct { int a; } T;
int T;
int main() { return 0; }
