// expect: ill-formed
// [dcl.init.general]/8: a variable of a type alias of a const-qualified type is const and needs an
// initializer, as `const int x;` does ([dcl.type.cv]/1)
typedef const int CI;
CI x;
int main() { return 0; }
