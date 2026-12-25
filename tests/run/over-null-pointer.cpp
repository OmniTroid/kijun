// expect: exit 21
// [conv.ptr]/1: 0 converts to int* by a null pointer conversion, a Conversion, worse than the identity
// to int; nullptr converts to int* and not to int
int f(int*) { return 1; }
int f(int) { return 2; }
int main() { return f(0) * 10 + f(nullptr); }
