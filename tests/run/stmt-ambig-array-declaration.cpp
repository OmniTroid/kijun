// expect: exit 4
// [stmt.ambig]/1 (its example `T(e)[5]`): a declaration of an array
typedef int T;
int main() { int x = 1; { T(x)[2] = {3, 4}; return x[1]; } }
