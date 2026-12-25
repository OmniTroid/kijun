// expect: exit 2
// [stmt.ambig]/2: `T(x) + 1;` cannot be a declaration, so it is an expression-statement
typedef int T;
int main() { int x = 2; T(x) + 1; return x; }
