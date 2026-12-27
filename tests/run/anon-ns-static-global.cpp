// expect: exit 3
// [class.union.anon]/2: static, at global scope
static union { int a; char c; };
int main() { a = 3; return a; }
