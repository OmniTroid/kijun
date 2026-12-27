// expect: ill-formed
// [dcl.typedef]/1: a typedef declaration without a declarator, defining an unnamed enumeration
typedef enum { a };
int main() { return a; }
