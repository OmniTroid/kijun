// expect: ill-formed
// [stmt.dcl]/2: a jump past the default-initialization of a class whose default constructor is not trivial
struct S { int a = 1; }; int main() { switch (1) { case 0: S s; case 1: break; } return 0; }
