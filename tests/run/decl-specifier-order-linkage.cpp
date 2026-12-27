// expect: exit 0
// [dcl.inline]/1, [dcl.link]/8: inline on the declaration directly contained in a linkage-specification, after a
// type name too, in both orders of a declaration and the definition, and in the braced form; a function with C
// language linkage declared in a namespace is the global one ([dcl.link]/7)
extern "C" inline int f() { return 1; }
extern "C" int inline f2() { return 2; }
extern "C" { inline int g(); }
int g() { return 3; }
extern "C" { int inline h() { return 4; } }
extern "C" int h();
extern "C" int k();
extern "C" inline int k() { return 5; }
int main() { return f() + f2() + g() + h() + k() - 15; }
