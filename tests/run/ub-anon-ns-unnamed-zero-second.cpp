// expect: undefined
// [basic.start.static]/2, [dcl.init.general]/6: zero-initialization initializes the first member only
namespace { union { int a; float f; }; }
int main() { return (int)f; }
