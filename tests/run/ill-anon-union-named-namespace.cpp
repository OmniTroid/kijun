// expect: ill-formed
// [class.union.anon]/2: an anonymous union in the scope of a namespace with external linkage, a named
// namespace ([basic.link]/4), uses the storage-class-specifier static
namespace N { union { int a; }; }
int main() { return 0; }
