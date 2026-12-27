// expect: ill-formed
// [dcl.type.cv]/1: a type alias of a const pointer type (`int* const`, and `const P` with `typedef int* P;`)
typedef int* P;
typedef const P CP;
int g = 1, h = 2;
CP p = &g;
int main() { p = &h; return 0; }
