// expect: ill-formed
// [class.union.anon]/2: an anonymous union at class scope has no storage-class-specifier, after the union too
struct O { union { int a; } static; };
int main() { return 0; }
