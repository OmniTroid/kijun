// expect: ill-formed
// [dcl.type.cv]/1, [expr.assign]/2: an alias-declaration of a const-qualified type; its variable cannot be
// assigned
using CI = const int;
int main() { CI x = 1; x = 2; return x; }
