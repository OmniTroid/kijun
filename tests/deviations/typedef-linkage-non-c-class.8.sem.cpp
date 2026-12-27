// expect: ill-formed
// [dcl.typedef]/5: a default member initializer
typedef struct { int a = 1; } X;
int main() { X x; return x.a - 1; }
