// expect: exit 2
// [basic.link]/4, [dcl.link]/5, /7: a function of an unnamed namespace has internal linkage, so a
// linkage-specification gives it no language linkage, and it is not the global function with C
// language linkage of its name: two functions, the global one found by ::g
namespace { extern "C" int g() { return 1; } }
extern "C" int g() { return 2; }
int main() { return ::g(); }
