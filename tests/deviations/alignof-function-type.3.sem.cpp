// expect: ill-formed
// [expr.alignof]/1 (S93): alignof of a function type named by a typedef-name, which is no object type
typedef int F(int);
int main() { return alignof(F); }
