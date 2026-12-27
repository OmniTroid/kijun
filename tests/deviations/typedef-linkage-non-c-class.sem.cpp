// expect: ill-formed
// [dcl.typedef]/5: an unnamed class with a typedef name for linkage purposes declares a member function
typedef struct { int a; int f(); } X;
int main() { X x{1}; return x.a - 1; }
