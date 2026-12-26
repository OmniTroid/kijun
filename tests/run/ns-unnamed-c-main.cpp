// expect: exit 0
// [basic.start.main]/3, [basic.link]/4, [dcl.link]/5: main declared with a linkage-specification in an
// unnamed namespace has internal linkage, so no C language linkage: not an entity named main with C
// language linkage, and not the main function, which is the global one
namespace { extern "C" int main(); }
int main() { return 0; }
