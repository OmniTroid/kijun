// expect: ill-formed
// [basic.scope.scope]/6: at block scope, a typedef name for linkage purposes and a variable of its name
int main() { typedef struct { int a; } L; int L = 0; return L; }
