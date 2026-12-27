// expect: ill-formed
// [class.union.anon]/1: no functions in an anonymous union
static union { int a; int f(); };
int main() { return 0; }
