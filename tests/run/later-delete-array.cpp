// expect: not in the reference yet
// [expr.delete]/1 (S63): an array delete expression
int main() { int* p = new int; delete [] p; return 0; }
