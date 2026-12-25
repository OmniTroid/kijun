// expect: exit 1
// [expr.eq]/5 in the condition of a conditional expression that Clang folds
union U { int a; int b; };
int main() { return &U::a != &U::b ? 2 : 1; }
