// expect: not in the reference yet
// [dcl.link]: overloading a function with C language linkage
extern "C" int putchar(int);
int putchar(const char*) { return 0; }
int main() { return putchar("x"); }
