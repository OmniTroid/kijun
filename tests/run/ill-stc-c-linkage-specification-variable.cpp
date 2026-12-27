// expect: ill-formed
// [dcl.link]/8: a declaration directly contained in a linkage-specification has no storage-class-specifier
extern "C" static int x;
int main() { return 0; }
