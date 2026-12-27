// expect: ill-formed
// [expr.type.conv]/2, [dcl.init.list]/3.9: CR{1.5} initializes the invented reference from the element, a narrowing
// conversion
typedef const int& CR;
int main() { return CR{1.5}; }
