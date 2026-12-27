// expect: ill-formed
// [dcl.typedef]/5: recursively: an unnamed member class with a default member initializer
typedef struct { struct { int g = 1; } n; } W;
int main() { W w; return w.n.g - 1; }
