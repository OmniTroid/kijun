// expect: exit 1
// [class.union.anon]/1, [basic.start.static]/2, [expr.const.init]: the address of a member of an
// anonymous union variable of a namespace is an address constant
namespace { static union { int a; float f; }; int* p = &a; }
int main() { *p = 1; return a; }
