// expect: ill-formed
// [class.union.anon]/2: an anonymous union in a namespace with external linkage uses static, not extern
extern union { int a; };
int main() { return 0; }
