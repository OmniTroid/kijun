// expect: ill-formed
// [dcl.typedef]/1: a typedef declaration without a declarator, defining a member class
struct S { typedef struct In { int a; }; };
int main() { S::In i{1}; return i.a - 1; }
