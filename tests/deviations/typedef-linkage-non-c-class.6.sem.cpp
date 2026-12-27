// expect: ill-formed
// [dcl.typedef]/5: a member type alias by an alias-declaration
typedef struct { using I = int; I a; } X;
int main() { X x{1}; return x.a - 1; }
