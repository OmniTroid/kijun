// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/2: a member without a default member initializer is not initialized by default-initialization
struct S { int a = 1; int b; }; int main() { S s; return s.b; }
