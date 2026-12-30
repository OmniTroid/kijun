// expect: exit 0
// [basic.stc.dynamic.general]/1, [basic.start.term] (S63): an object with dynamic storage duration that no delete-expression
// destroys is never destroyed: neither at the end of its block nor at termination, a namespace-scope pointer's object included
extern "C" int putchar(int);
struct S { ~S() { putchar('d'); } };
S* g = new S;
int main() { S* p = new S; (void)p; putchar('m'); return g != p ? 0 : 1; }
