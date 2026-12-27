// expect: exit 0
// [basic.start.static]/2, [dcl.init.general]/6: zero-initialization of the anonymous union variable
// initializes its first member
namespace { union { int a; float f; }; }
int main() { return a; }
