// expect: undefined: a call through the null pointer value of a pointer to function, which points to no function [expr.call]/1
// [expr.call]/1 (S92): the null pointer value points to no function
int main() { int (*p)(int) = nullptr; return p(1); }
