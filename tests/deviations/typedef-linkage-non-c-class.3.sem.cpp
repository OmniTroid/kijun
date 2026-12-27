// expect: ill-formed
// [dcl.typedef]/5: an assignment operator
typedef struct { int a; void operator=(int v) { a = v; } } X;
int main() { X x{0}; x = 1; return x.a - 1; }
