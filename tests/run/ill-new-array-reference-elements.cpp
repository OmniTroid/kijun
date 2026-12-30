// expect: ill-formed
// [expr.new]/1 (S64): the allocated type, an array of references, is no object type
int main() { (void)new int&[2]; return 0; }
