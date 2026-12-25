// expect: ill-formed
// [conv.ptr]/1: a null pointer constant is an integer literal
int main() { int* p = 0.0; return p == 0; }
