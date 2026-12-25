// expect: ill-formed
// [expr.assign]/1: a const referent is not modifiable
int main() { int x = 0; const int& r = x; r = 1; return x; }
