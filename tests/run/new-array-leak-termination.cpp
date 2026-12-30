// expect: exit 0
// [basic.stc.dynamic.general]/1 (S64): the elements of an array no array delete expression deletes are never destroyed,
// neither at the end of the block nor at termination
extern "C" int putchar(int);
struct S { ~S() { putchar('d'); } };
S* g = new S[2];
int main() { S* p = new S[3]; (void)p; return 0; }
