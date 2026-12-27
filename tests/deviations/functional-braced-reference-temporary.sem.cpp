// expect: exit 7
// [expr.type.conv]/2, [dcl.init.list]/3.9: CR{i} for `typedef const int& CR;` direct-initializes the invented
// reference from i, reference-related: it binds directly to i, so r refers to i
typedef const int& CR;
int i = 5;
int main() { const int& r = CR{i}; i = 7; return r; }
