// expect: ill-formed
// [dcl.typedef]/5: the paragraph's example: a member function defined in the class
typedef struct { int a; int f() { return a; } } X;
int main() { X x{1}; return x.f() - 1; }
