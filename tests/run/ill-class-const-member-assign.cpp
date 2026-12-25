// expect: ill-formed
// [expr.assign]/1: a const member is not modifiable
struct S { const int c; int d; }; int main() { S s{1, 2}; s.c = 3; return 0; }
