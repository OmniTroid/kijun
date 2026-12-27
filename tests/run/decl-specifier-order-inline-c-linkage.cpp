// expect: not in the reference yet
// [dcl.inline], [dcl.link]: inline on the declaration directly contained in a linkage-specification
extern "C" inline int f() { return 1; }
int main() { return f() - 1; }
