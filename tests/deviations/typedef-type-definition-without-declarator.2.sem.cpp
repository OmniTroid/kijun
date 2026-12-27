// expect: ill-formed
// [dcl.typedef]/1: a typedef declaration without a declarator, defining a named enumeration
typedef enum E { a };
int main() { return a; }
