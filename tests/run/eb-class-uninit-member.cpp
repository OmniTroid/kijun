// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.general]/6: default-initialization leaves the members of an automatic object erroneous
struct S { int a, b; }; int main() { S s; s.a = 1; return s.b; }
