// expect: ill-formed
// [dcl.typedef]/5: a member type alias by a typedef declaration
typedef struct { typedef int I; I a; } X;
int main() { X x{1}; return x.a - 1; }
