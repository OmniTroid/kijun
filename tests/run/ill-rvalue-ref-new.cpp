// expect: ill-formed
// [expr.new]/1 (S90): the allocated type is a complete object type, not a reference
int main() { int* p = new int&&; return 0; }
