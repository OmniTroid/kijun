// expect: ill-formed
// [dcl.typedef]/5: at block scope: a local class with a member function
int main() { typedef struct { int a; int f() { return a; } } L; L l{1}; return l.f() - 1; }
