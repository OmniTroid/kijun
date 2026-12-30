// expect: ill-formed
// [expr.new]/1 (S64): an array of an incomplete class type
struct S;
int main() { S* p = new S[2]; (void)p; return 0; }
