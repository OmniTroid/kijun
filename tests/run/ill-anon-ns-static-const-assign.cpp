// expect: ill-formed
// [expr.assign]/1, [class.union.anon]/1: a const member of an anonymous union variable is not modifiable
static union { const int k = 6; long l; };
int main() { k = 1; return 0; }
