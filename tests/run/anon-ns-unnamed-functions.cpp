// expect: exit 6
// [class.union.anon]/1: the members of an anonymous union of a namespace in functions of the namespace
namespace { static union { int a; long b; }; int get() { return a; } void set(int v) { a = v; } }
int main() { set(6); return get(); }
