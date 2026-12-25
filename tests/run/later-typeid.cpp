// expect: not in the reference yet
// [expr.sizeof], [dcl.name]: `sizeof` of an array type-id
int main() { return sizeof(int[3]) == 12; }
