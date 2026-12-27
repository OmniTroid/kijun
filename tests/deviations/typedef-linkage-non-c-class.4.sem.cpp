// expect: ill-formed
// [dcl.typedef]/5: a deleted assignment operator
typedef struct { int a; void operator=(const int&) = delete; } X;
int main() { X x{1}; return x.a - 1; }
