// expect: not in the reference yet
// [dcl.constinit]: the constinit specifier
constinit int x = 1;
int main() { return x - 1; }
