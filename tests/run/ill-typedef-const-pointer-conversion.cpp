// expect: ill-formed
// [conv.qual]: a pointer to a type alias of a const-qualified type does not convert to `int*`
typedef const int CI;
int main() { CI x = 1; CI* p = &x; int* q = p; return *q; }
