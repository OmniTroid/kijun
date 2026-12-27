// expect: ill-formed
// [dcl.typedef]/5: recursively: an anonymous union with a default member initializer
typedef struct { union { int a = 1; float f; }; } W;
int main() { W w; return w.a - 1; }
