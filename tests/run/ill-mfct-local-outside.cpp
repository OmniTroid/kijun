// expect: ill-formed
// [class.local]/2: a member of a local class cannot be defined outside it
int main() { struct L { int f(); }; return 0; } int L::f() { return 0; }
