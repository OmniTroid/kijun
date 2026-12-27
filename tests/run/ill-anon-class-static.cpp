// expect: ill-formed
// [class.union.anon]/2: an anonymous union declaration at class scope has no storage-class-specifier
struct S { static union { int a; }; };
int main() { return 0; }
