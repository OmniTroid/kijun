// expect: exit 0
// [expr.delete]/2, /5, /6 (S64): the operand of an array delete expression may be the null pointer value: no destructor
// runs and nothing is deallocated
extern "C" int putchar(int);
struct S { ~S() { putchar('d'); } };
int main() { S* p = nullptr; delete[] p; int* q = nullptr; ::delete[] q; return 0; }
