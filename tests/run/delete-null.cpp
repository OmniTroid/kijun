// expect: exit 0
// [expr.delete]/5, /6 (S63): for the null pointer value no destructor is invoked (and, by the policy, no deallocation
// function called, as Clang and GCC: DESIGN.md component 1)
extern "C" int putchar(int);
struct S { ~S() { putchar('d'); } };
int main() { S* p = nullptr; delete p; int* q = 0; delete q; putchar('x'); return 0; }
