// expect: ill-formed
// [expr.new]/1 (S64): an array of void is no complete object type
int main() { (void)new void[2]; return 0; }
