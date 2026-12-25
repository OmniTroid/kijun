// expect: exit 7
// [stmt.ambig]/2: `S(x).v;` cannot be a declaration, so it is an expression-statement
struct S { int v = 7; S(int) {} S() {} };
int main() { int x = 1; S(x).v; return S(x).v; }
