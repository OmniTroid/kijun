// expect: exit 7
// [expr.type.conv]/2, [dcl.init.list]/3.9: R{i} for `typedef int& R;` binds directly to the lvalue i
typedef int& R;
int i = 5;
int main() { int& r = R{i}; r = 7; return i; }
