// expect: exit 0
// [dcl.inline]/1, [dcl.link]/8: inline on the declaration directly contained in a linkage-specification
extern "C" inline int f() { return 1; }
int main() { return f() - 1; }
