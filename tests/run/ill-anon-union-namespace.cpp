// expect: ill-formed
// [class.union.anon]/2: an anonymous union in a namespace with external linkage is static
union { int a; }; int main() { return 0; }
