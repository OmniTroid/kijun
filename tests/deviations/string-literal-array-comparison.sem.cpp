// expect: ill-formed
// [expr.eq]/1, /2: two string-literals, of array type, compared: neither is converted to a pointer, and arrays are not
// scalar (S54). GCC accepts it (catalogue entry string-literal-array-comparison).
int main() { return "foo" == "foo"; }
