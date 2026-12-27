// expect: ill-formed
// [dcl.typedef]/5: in a class: a member class with a member function
struct S { typedef struct { int a; int f() { return a; } } N; };
int main() { S::N n{1}; return n.f() - 1; }
