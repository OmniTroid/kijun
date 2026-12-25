// expect: ill-formed
// [stmt.ambig]/1, [basic.scope.scope]/6: `T(y);` is a declaration of `y`, which conflicts with the
// variable declared before in the same block
typedef int T;
int main() { int y = 1; T(y); return 0; }
