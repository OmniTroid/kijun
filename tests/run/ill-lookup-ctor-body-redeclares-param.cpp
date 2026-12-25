// expect: ill-formed
// [basic.scope.block]/2: a declaration in the outermost block of a constructor's function body
// conflicts with a parameter, in the function parameter scope that is its parent scope.
struct S { S(int m) { int m = 1; } };
int main() { S s(5); return 0; }
