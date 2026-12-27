// expect: ill-formed
// [expr.type.conv]/2, [dcl.init.list]/3.9, [dcl.init.ref]/5.2: R{1} for `typedef int& R;` binds a reference to non-const
// to an rvalue
typedef int& R;
int main() { return R{1}; }
