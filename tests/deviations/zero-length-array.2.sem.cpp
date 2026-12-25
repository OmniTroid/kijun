// expect: ill-formed
// [dcl.array]/1: an array bound is greater than zero
int main() { int a[0]; return sizeof a; }
