// expect: not in the reference yet
// [expr.cast]/2: `( nofun-type-id ) cast-expression` with the nofun-type-id `int(&)[2]` ([dcl.name]/1); before S47 called
// ill-formed ("expected an expression"), a bug
int main() { int a[2] = {1, 2}; return ((int(&)[2])a)[1] - 2; }
