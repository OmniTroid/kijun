// expect: exit 5
// [stmt.ambig]/1 (its example `T(d),e,f=3`): a declaration with several declarators
typedef int T;
int main() { int x = 1; { T(x), y = 2; x = 3; return x + y; } }
