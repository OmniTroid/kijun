// expect: ill-formed
// [basic.scope.scope]/6: a typedef name for linkage purposes named as a variable of its scope
int T;
typedef struct { int a; } T;
int main() { return 0; }
