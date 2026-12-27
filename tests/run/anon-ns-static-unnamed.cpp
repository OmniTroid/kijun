// expect: exit 2
// [class.union.anon]/2: static in an unnamed namespace, redundant but valid
namespace { static union { int a; }; }
int main() { a = 2; return a; }
