// expect: ill-formed
// [dcl.ref]/1: a reference to a type alias of a const-qualified type refers to const
typedef const int CI;
int g = 4;
CI& r = g;
int main() { r = 1; return 0; }
