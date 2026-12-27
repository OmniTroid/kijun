// expect: exit 5
// [class.union.anon]/1, [basic.start.static]/2, [class.base.init]/9: a default member initializer of an
// anonymous union variable of a namespace: constant initialization
namespace { union { int a; long b = 5; }; }
int main() { return (int)b; }
