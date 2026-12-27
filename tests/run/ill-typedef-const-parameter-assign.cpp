// expect: ill-formed
// [dcl.fct]/5: the parameter of a type alias of a const-qualified type is const in the body
typedef const int CI;
int f(CI x) { x = 2; return x; }
int main() { return f(1); }
