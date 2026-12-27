// expect: exit 3
// [class.union.anon]/1, /2: anonymous unions of an unnamed namespace (static, which GCC requires there), each
// an object of its own
namespace { static union { int a; }; static union { int b; }; }
int main() { a = 1; b = 2; return (&a != &b) ? a + b : 0; }
