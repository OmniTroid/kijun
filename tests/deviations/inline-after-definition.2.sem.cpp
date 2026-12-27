// expect: ill-formed
// [dcl.inline]/4: the first inline declaration of a function with C language linkage after its definition,
// directly contained in a linkage-specification
extern "C" int f() { return 1; }
extern "C" inline int f();
int main() { return f() - 1; }
