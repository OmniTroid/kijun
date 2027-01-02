// expect: ill-formed
// [expr.sizeof]/1 (S93): sizeof of a function type named by a typedef-name
typedef int F(int);
int main() { return sizeof(F); }
