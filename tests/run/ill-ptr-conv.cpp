// expect: ill-formed
// [conv.ptr]: only a null pointer constant converts from an integer
int main() { int* p = 1; return 0; }
