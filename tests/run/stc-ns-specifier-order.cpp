// expect: exit 15
// [dcl.spec.general]/1: the decl-specifiers in any order
static int a = 1;
int static b = 2;
static const int c = 3;
const static int d = 4;
unsigned static e = 5;
int main() { return a + b + c + d + (int)e; }
