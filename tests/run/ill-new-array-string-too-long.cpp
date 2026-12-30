// expect: ill-formed
// [expr.new]/8 (S64): the initializers of a string-literal include its terminating '\0', three for the bound two
int main() { char* p = new char[2]{"ab"}; delete[] p; return 0; }
